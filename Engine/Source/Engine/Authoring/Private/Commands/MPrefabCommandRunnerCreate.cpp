#include "Commands/MPrefabCommandRunner.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FAssetFiles.h"
#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "World/FWorldAssetTypes.h"

TResult<FCommandResult> MPrefabCommandRunner::Create(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Root = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Root);
    const FString Name = Arguments.GetArgumentOr("name", Root->GetName());
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckName(Name, "a prefab"));
    const TResult<FString> CheckedFolder =
        FAssetCommands::CheckFolder(Arguments.GetArgumentOr("folder", "Prefabs"), *Context.Assets);
    ENGINE_RETURN_IF_ERROR(CheckedFolder);
    const FString& Folder = *CheckedFolder;

    // The root and its descendants; nested instances stay nested
    if (!MPrefabLibrary::IsSavedAsObject(*Root) && MPrefabLibrary::FindInstanceRoot(*Root).IsValid())
    {
        return MakeError("'{}' is inside the instance '{}': make the prefab from the instance's root, or unpack the "
                         "instance first with prefab.unpack.",
            Root->GetName(), MPrefabLibrary::FindInstanceRoot(*Root).GetName());
    }
    TArray<MEntity> Entities;
    FWorldCommands::AddHierarchy(*Root, Entities);
    for (const MEntity Entity : Entities)
    {
        if (!Entity.GetId().IsValid())
        {
            return MakeError("'{}' has no id: it was made by the game while it plays.", Entity.GetName());
        }
    }
    const FString File = FAssetFile::GetPath(FPath::Combine(Context.Assets->GetContentDirectory(), Folder), Name);
    if (FFileSystem::Exists(File))
    {
        return MakeError("Content/{}/{} exists already: choose another name.", Folder, Name);
    }
    TMap<FEntityId, FEntityId> InstanceIds;
    const TResult<FAssetId> Prefab = WritePrefab(File, Name, Entities, InstanceIds);
    ENGINE_RETURN_IF_ERROR(Prefab);

    // The entities become the first instance
    const FString RootName(Root->GetName());
    const TResult<MEntity> Instance = ReplaceWithInstance(Entities, *Prefab, InstanceIds);
    if (Instance.IsError())
    {
        return MakeError("Made the prefab {}/{}, but cannot place it: {}", Folder, Name, Instance.GetError().Message);
    }
    const FString Message = FString::Format("Made the prefab {}/{} with {} {}; '{}' is its first instance.", Folder,
        Name, Entities.Num(), Entities.Num() == 1 ? "entity" : "entities", RootName);
    return FCommandResult(Message, Instance->GetNumber());
}

TResult<FAssetId> MPrefabCommandRunner::WritePrefab(const FString& File, const FString& Name,
    const TArray<MEntity>& Entities, TMap<FEntityId, FEntityId>& InstanceIds) const
{
    // Copies with new ids in a world of their own
    TArray<MEntity> Objects;
    for (const MEntity Entity : Entities)
    {
        if (MPrefabLibrary::IsSavedAsObject(Entity))
        {
            Objects.Add(Entity);
        }
    }
    const TUniquePtr<MWorld> Scratch = MWorld::Create();
    TMap<FEntityId, FEntityId> CopyIds;
    const TResult<TArray<MEntity>> Copies =
        FScene::CopyObjects(Objects, *Scratch, *Context.Types, Context.Prefabs, &CopyIds);
    ENGINE_RETURN_IF_ERROR(Copies);
    const MEntity CopiedRoot = (*Copies)[0];
    CopiedRoot.SetName(Name);
    CopiedRoot.SetFolder("");
    if (FTransformComponent* const Transform = CopiedRoot.FindComponentToEdit<FTransformComponent>())
    {
        Transform->Local.Location = FVector::Zero();
    }

    // The prefab's file, with a new id
    const FString Content = Context.Assets->GetContentDirectory();
    const TResult<FAssetId> PrefabId = FScene::CreateFile(File, FWorldAssetTypes::Prefab, Content, TArrayView<const FString>());
    ENGINE_RETURN_IF_ERROR(PrefabId);
    ENGINE_RETURN_IF_ERROR(SavePrefab(FScene::GetEntitiesDirectory(Content, *PrefabId), *Scratch));
    if (Context.OnFilesChanged)
    {
        Context.OnFilesChanged();
    }

    // Each entity's id in the instance, through its copy's place in the prefab
    const FEntityId RootId = Entities[0].GetId();
    for (const auto& [OldId, CopyId] : CopyIds)
    {
        const FString Path = MPrefabLibrary::MakePath(Scratch->FindById(CopyId), CopiedRoot.GetId());
        if (const FEntityId NewId = MPrefabLibrary::GetInstanceId(RootId, Path); NewId != OldId)
        {
            InstanceIds.Add(OldId, NewId);
        }
    }
    return *PrefabId;
}

TResult<MEntity> MPrefabCommandRunner::ReplaceWithInstance(
    const TArray<MEntity>& Entities, FAssetId Prefab, const TMap<FEntityId, FEntityId>& InstanceIds) const
{
    const MEntity Root = Entities[0];
    const FString RootName(Root.GetName());
    const FString RootFolder(Root.GetFolder());
    const MEntity Parent = Root.GetParent();
    const FEntityId RootId = Root.GetId();
    const TOptional<FTransform> Place = Root.HasComponent<FTransformComponent>()
        ? TOptional<FTransform>(Root.GetComponent<FTransformComponent>().Local)
        : TOptional<FTransform>();
    for (const MEntity Entity : Entities)
    {
        GetTransactions().Modify(Entity);
    }
    Root.Destroy();
    const TResult<MEntity> Instance = Context.Prefabs->Instantiate(GetWorld(), Prefab, Parent, RootId);
    ENGINE_RETURN_IF_ERROR(Instance);
    FWorldCommands::RecordCreated(GetTransactions(), *Instance, Context.Prefabs);
    Instance->SetName(RootName);
    Instance->SetFolder(RootFolder);

    // References elsewhere in the scene to the old entities point at the instance's
    MoveReferences(InstanceIds);
    if (FTransformComponent* const Transform = Instance->FindComponentToEdit<FTransformComponent>();
        Transform != nullptr && Place.IsSet())
    {
        Transform->Local = Place.GetValue();
        Transform->bTeleport = true;
    }
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, *Instance);
    return Instance;
}

void MPrefabCommandRunner::MoveReferences(const TMap<FEntityId, FEntityId>& NewIds) const
{
    for (const MEntity Entity : GetWorld().GetAuthoredEntities())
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
    const TArray<const MSceneDocument*> Documents = FAssetFiles::GetDocuments(InContext);
    for (const MSceneDocument* const Document : Documents)
    {
        if (&Document->GetWorld() == &World)
        {
            return Document->CheckCanHold(Placed, Documents);
        }
    }
    return {};
}

TResult<FCommandResult> MPrefabCommandRunner::Place(const MCommandArguments& Arguments)
{
    static constexpr FName Placeable[] = {FWorldAssetTypes::Prefab, FWorldAssetTypes::Scene};
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("prefab"), Placeable);
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<MEntity> Parent = FWorldCommands::GetOptionalEntity(GetWorld(), Arguments, "parent");
    ENGINE_RETURN_IF_ERROR(Parent);
    const TResult<FVector> Location = FWorldCommands::ReadLocation(Arguments, Context.GetNewLocation);
    ENGINE_RETURN_IF_ERROR(Location);
    ENGINE_RETURN_IF_ERROR(CheckCanHold(Context, GetWorld(), Entry->Id));
    const TResult<MEntity> Root = Context.Prefabs->Instantiate(GetWorld(), Entry->Id, *Parent);
    ENGINE_RETURN_IF_ERROR(Root);
    FWorldCommands::RecordCreated(GetTransactions(), *Root, Context.Prefabs);
    FWorldCommands::GiveFreeName(*Root);
    if (FTransformComponent* const Transform = Root->FindComponentToEdit<FTransformComponent>())
    {
        Transform->Local.Location = *Location;
        Transform->bTeleport = true;
    }
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, *Root);
    const FString Message = FString::Format(
        "Placed '{}', an instance of {}.", Root->GetName(), MAssetRegistry::GetDisplayName(*Entry));
    return FCommandResult(Message, Root->GetNumber());
}
