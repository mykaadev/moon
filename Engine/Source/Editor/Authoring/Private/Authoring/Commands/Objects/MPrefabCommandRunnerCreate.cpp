#include "Authoring/Commands/Objects/MPrefabCommandRunner.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LAssetFilesLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Components/CTransformComponent.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

TResult<FCommandResult> MPrefabCommandRunner::Create(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Root = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Root);
    const FString Name = Arguments.GetArgumentOr("name", Root->GetName());
    ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckName(Name, "a prefab"));
    const TResult<FString> CheckedFolder =
        LAssetCommandsLibrary::CheckFolder(Arguments.GetArgumentOr("folder", "Prefabs"), *Context.Assets);
    ENGINE_RETURN_IF_ERROR(CheckedFolder);
    const FString& Folder = *CheckedFolder;

    // The root and its descendants; nested instances stay nested
    if (!SPrefabLibrarySubsystem::IsSavedAsObject(*Root) && SPrefabLibrarySubsystem::FindInstanceRoot(*Root).IsValid())
    {
        return MakeError("'{}' is inside the instance '{}': make the prefab from the instance's root, or unpack the "
                         "instance first with prefab.unpack.",
            Root->GetName(), SPrefabLibrarySubsystem::FindInstanceRoot(*Root).GetName());
    }
    TArray<FEntity> Entities;
    LWorldCommandsLibrary::AddHierarchy(*Root, Entities);
    for (const FEntity Entity : Entities)
    {
        if (!Entity.GetId().IsValid())
        {
            return MakeError("'{}' has no id: it was made by the game while it plays.", Entity.GetName());
        }
    }
    const FString File = LAssetFileLibrary::GetPath(LPathLibrary::Combine(Context.Assets->GetContentDirectory(), Folder), Name);
    if (LFileSystemLibrary::Exists(File))
    {
        return MakeError("Content/{}/{} exists already: choose another name.", Folder, Name);
    }
    TMap<FEntityId, FEntityId> InstanceIds;
    const TResult<FAssetId> Prefab = WritePrefab(File, Name, Entities, InstanceIds);
    ENGINE_RETURN_IF_ERROR(Prefab);

    // The entities become the first instance
    const FString RootName(Root->GetName());
    const TResult<FEntity> Instance = ReplaceWithInstance(Entities, *Prefab, InstanceIds);
    if (Instance.IsError())
    {
        return MakeError("Made the prefab {}/{}, but cannot place it: {}", Folder, Name, Instance.GetError().Message);
    }
    const FString Message = FString::Format("Made the prefab {}/{} with {} {}; '{}' is its first instance.", Folder,
        Name, Entities.Num(), Entities.Num() == 1 ? "entity" : "entities", RootName);
    return FCommandResult(Message, Instance->GetNumber());
}

TResult<FAssetId> MPrefabCommandRunner::WritePrefab(const FString& File, const FString& Name,
    const TArray<FEntity>& Entities, TMap<FEntityId, FEntityId>& InstanceIds) const
{
    // Copies with new ids in a world of their own
    TArray<FEntity> Objects;
    for (const FEntity Entity : Entities)
    {
        if (SPrefabLibrarySubsystem::IsSavedAsObject(Entity))
        {
            Objects.Add(Entity);
        }
    }
    const TUniquePtr<MWorld> Scratch = MWorld::Create();
    TMap<FEntityId, FEntityId> CopyIds;
    const TResult<TArray<FEntity>> Copies =
        LSceneLibrary::CopyObjects(Objects, *Scratch, *Context.Types, Context.Prefabs, &CopyIds);
    ENGINE_RETURN_IF_ERROR(Copies);
    const FEntity CopiedRoot = (*Copies)[0];
    CopiedRoot.SetName(Name);
    CopiedRoot.SetFolder("");
    if (CTransformComponent* const Transform = CopiedRoot.FindComponentToEdit<CTransformComponent>())
    {
        Transform->Local.Location = FVector::Zero();
    }

    // The prefab's file, with a new id
    const FString Content = Context.Assets->GetContentDirectory();
    const TResult<FAssetId> PrefabId = LSceneLibrary::CreateFile(File, FWorldAssetTypes::Prefab, Content, TArrayView<const FString>());
    ENGINE_RETURN_IF_ERROR(PrefabId);
    ENGINE_RETURN_IF_ERROR(SavePrefab(LSceneLibrary::GetEntitiesDirectory(Content, *PrefabId), *Scratch));
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }

    // Each entity's id in the instance, through its copy's place in the prefab
    const FEntityId RootId = Entities[0].GetId();
    for (const auto& [OldId, CopyId] : CopyIds)
    {
        const FString Path = SPrefabLibrarySubsystem::MakePath(Scratch->FindById(CopyId), CopiedRoot.GetId());
        if (const FEntityId NewId = SPrefabLibrarySubsystem::GetInstanceId(RootId, Path); NewId != OldId)
        {
            InstanceIds.Add(OldId, NewId);
        }
    }
    return *PrefabId;
}

TResult<FEntity> MPrefabCommandRunner::ReplaceWithInstance(
    const TArray<FEntity>& Entities, FAssetId Prefab, const TMap<FEntityId, FEntityId>& InstanceIds) const
{
    const FEntity Root = Entities[0];
    const FString RootName(Root.GetName());
    const FString RootFolder(Root.GetFolder());
    const FEntity Parent = Root.GetParent();
    const FEntityId RootId = Root.GetId();
    const TOptional<FTransform> Place = Root.HasComponent<CTransformComponent>()
        ? TOptional<FTransform>(Root.GetComponent<CTransformComponent>().Local)
        : TOptional<FTransform>();
    for (const FEntity Entity : Entities)
    {
        GetTransactions().Modify(Entity);
    }
    Root.Destroy();
    const TResult<FEntity> Instance = Context.Prefabs->Instantiate(GetWorld(), Prefab, Parent, RootId);
    ENGINE_RETURN_IF_ERROR(Instance);
    LWorldCommandsLibrary::RecordCreated(GetTransactions(), *Instance, Context.Prefabs);
    Instance->SetName(RootName);
    Instance->SetFolder(RootFolder);

    // References elsewhere in the scene to the old entities point at the instance's
    MoveReferences(InstanceIds);
    if (CTransformComponent* const Transform = Instance->FindComponentToEdit<CTransformComponent>();
        Transform != nullptr && Place.IsSet())
    {
        Transform->Local = Place.GetValue();
        Transform->bTeleport = true;
    }
    GetWorld().RefreshTransforms();
    LWorldCommandsLibrary::Select(Context.Select, *Instance);
    return Instance;
}

void MPrefabCommandRunner::MoveReferences(const TMap<FEntityId, FEntityId>& NewIds) const
{
    for (const FEntity Entity : GetWorld().GetAuthoredEntities())
    {
        if (Context.Types->HasReferencesTo(Entity, NewIds))
        {
            GetTransactions().Modify(Entity);
            Context.Types->RemapReferences(Entity, NewIds);
        }
    }
}

TResult<void> MPrefabCommandRunner::CheckCanHold(
    const FAuthoringCommandContext& InContext, const MWorld& World, FAssetId Placed)
{
    const TArray<const MSceneDocument*> Documents = LAssetFilesLibrary::GetDocuments(InContext);
    for (const MSceneDocument* const Document : Documents)
    {
        if (&Document->GetWorld() == &World)
        {
            return Document->CheckCanHold(Placed, Documents);
        }
    }
    return {};
}

TResult<FCommandResult> MPrefabCommandRunner::Place(const FCommandArguments& Arguments)
{
    static constexpr FName Placeable[] = {FWorldAssetTypes::Prefab, FWorldAssetTypes::Scene};
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("prefab"), Placeable);
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<FEntity> Parent = LWorldCommandsLibrary::GetOptionalEntity(GetWorld(), Arguments, "parent");
    ENGINE_RETURN_IF_ERROR(Parent);
    const TResult<FVector> Location = LWorldCommandsLibrary::ReadLocation(Arguments, Context.GetNewLocation);
    ENGINE_RETURN_IF_ERROR(Location);
    ENGINE_RETURN_IF_ERROR(CheckCanHold(Context, GetWorld(), Entry->Id));
    const TResult<FEntity> Root = Context.Prefabs->Instantiate(GetWorld(), Entry->Id, *Parent);
    ENGINE_RETURN_IF_ERROR(Root);
    LWorldCommandsLibrary::RecordCreated(GetTransactions(), *Root, Context.Prefabs);
    LWorldCommandsLibrary::GiveFreeName(*Root);
    if (CTransformComponent* const Transform = Root->FindComponentToEdit<CTransformComponent>())
    {
        Transform->Local.Location = *Location;
        Transform->bTeleport = true;
    }
    GetWorld().RefreshTransforms();
    LWorldCommandsLibrary::Select(Context.Select, *Root);
    const FString Message = FString::Format(
        "Placed '{}', an instance of {}.", Root->GetName(), MAssetRegistry::GetDisplayName(*Entry));
    return FCommandResult(Message, Root->GetNumber());
}
