#include "Commands/MPrefabCommandRunner.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"

TResult<FCommandResult> MPrefabCommandRunner::Create(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Root = GetEntity(Arguments);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    const FString* const GivenName = Arguments.Find("name");
    const FString Name = GivenName != nullptr ? *GivenName : FString(Root->GetName());
    if (const TResult<void> Checked = FAssetCommands::CheckName(Name, "a prefab"); Checked.IsError())
    {
        return Checked.GetError();
    }
    const FString* const GivenFolder = Arguments.Find("folder");
    const TResult<FString> CheckedFolder =
        FAssetCommands::CheckFolder(GivenFolder != nullptr ? GivenFolder->View() : FStringView("Prefabs"));
    if (CheckedFolder.IsError())
    {
        return CheckedFolder.GetError();
    }
    const FString& Folder = *CheckedFolder;

    // The root and everything under it. Instances among them nest in the new prefab; an instance's root as the root
    // makes a variant of its prefab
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
    const FString Directory = FPath::Combine(FPath::Combine(Context.Assets->GetContentDirectory(), Folder), Name);
    if (FFileSystem::Exists(Directory))
    {
        return MakeError("Content/{}/{} exists already: choose another name.", Folder, Name);
    }
    TMap<FEntityId, FEntityId> InstanceIds;
    const FString File = FPath::Combine(Directory, FString::Format("{}.{}", Name, MPrefabLibrary::FileExtension));
    const TResult<FAssetId> Prefab = WritePrefab(File, Name, Entities, InstanceIds);
    if (Prefab.IsError())
    {
        return Prefab.GetError();
    }

    // The entities become the first instance
    const FString RootName(Root->GetName());
    const TResult<MEntity> Instance = ReplaceWithInstance(Entities, *Prefab, InstanceIds);
    if (Instance.IsError())
    {
        return MakeError("Made the prefab {}/{}, but cannot place it: {}", Folder, Name, Instance.GetError().Message);
    }
    return FCommandResult{.Message = FString::Format("Made the prefab {}/{} with {} {}; '{}' is its first instance.",
                              Folder, Name, Entities.Num(), Entities.Num() == 1 ? "entity" : "entities", RootName),
        .Entity = *Instance};
}

TResult<FAssetId> MPrefabCommandRunner::WritePrefab(const FString& File, const FString& Name,
    const TArray<MEntity>& Entities, TMap<FEntityId, FEntityId>& InstanceIds) const
{
    // Copies with new ids in a world of their own: the root without a parent or a folder, at the origin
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
    if (Copies.IsError())
    {
        return Copies.GetError();
    }
    const MEntity CopiedRoot = (*Copies)[0];
    CopiedRoot.SetName(Name);
    CopiedRoot.SetFolder("");
    if (FTransformComponent* const Transform = CopiedRoot.FindToEdit<FTransformComponent>())
    {
        Transform->Local.Location = FVector::Zero();
    }

    // The prefab's files, and its .meta with a new id
    if (const TResult<void> Made = FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(File)); Made.IsError())
    {
        return Made.GetError();
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(File, MPrefabLibrary::MakePrefabFileText());
        Written.IsError())
    {
        return Written.GetError();
    }
    if (const TResult<int32> Saved = SavePrefab(File, *Scratch); Saved.IsError())
    {
        return Saved.GetError();
    }
    const FAssetMeta Meta{.Id = FAssetId::New(), .Type = EAssetType::Prefab};
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(File)); Saved.IsError())
    {
        return Saved.GetError();
    }
    if (Context.OnChanged)
    {
        Context.OnChanged();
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
    return Meta.Id;
}

TResult<MEntity> MPrefabCommandRunner::ReplaceWithInstance(
    const TArray<MEntity>& Entities, FAssetId Prefab, const TMap<FEntityId, FEntityId>& InstanceIds) const
{
    const MEntity Root = Entities[0];
    const FString RootName(Root.GetName());
    const FString RootFolder(Root.GetFolder());
    const MEntity Parent = Root.GetParent();
    const FEntityId RootId = Root.GetId();
    const TOptional<FTransform> Place = Root.Has<FTransformComponent>()
        ? TOptional<FTransform>(Root.Get<FTransformComponent>().Local)
        : TOptional<FTransform>();
    for (const MEntity Entity : Entities)
    {
        GetTransactions().Modify(Entity);
    }
    Root.Destroy();
    const TResult<MEntity> Instance = Context.Prefabs->Instantiate(GetWorld(), Prefab, Parent, RootId);
    if (Instance.IsError())
    {
        return Instance.GetError();
    }
    FWorldCommands::RecordCreated(GetTransactions(), *Instance);
    Instance->SetName(RootName);
    Instance->SetFolder(RootFolder);

    // References elsewhere in the scene to the old entities point at the instance's
    for (const MEntity Other : GetWorld().GetAuthoredEntities())
    {
        if (Context.Types->HasReferencesTo(Other, InstanceIds))
        {
            GetTransactions().Modify(Other);
            Context.Types->RemapReferences(Other, InstanceIds);
        }
    }
    if (FTransformComponent* const Transform = Instance->FindToEdit<FTransformComponent>();
        Transform != nullptr && Place.IsSet())
    {
        Transform->Local = Place.GetValue();
        Transform->bTeleport = true;
    }
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, *Instance);
    return Instance;
}

TResult<FCommandResult> MPrefabCommandRunner::Place(const MCommandArguments& Arguments)
{
    const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Arguments.Find("prefab"), *Context.Assets);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    if (Entry->Type != EAssetType::Prefab && Entry->Type != EAssetType::Scene)
    {
        return MakeError(
            "{} is neither a prefab nor a scene.", FAssetCommands::GetContentPath(*Entry, *Context.Assets));
    }
    const TResult<MEntity> Parent = FWorldCommands::GetOptionalEntity(GetWorld(), Arguments, "parent");
    if (Parent.IsError())
    {
        return Parent.GetError();
    }
    const TResult<FVector> Location = FWorldCommands::ReadLocation(Arguments, Context.GetNewLocation);
    if (Location.IsError())
    {
        return Location.GetError();
    }
    const TResult<MEntity> Root = Context.Prefabs->Instantiate(GetWorld(), Entry->Id, *Parent);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    FWorldCommands::RecordCreated(GetTransactions(), *Root);
    FWorldCommands::GiveFreeName(*Root);
    if (FTransformComponent* const Transform = Root->FindToEdit<FTransformComponent>())
    {
        Transform->Local.Location = *Location;
        Transform->bTeleport = true;
    }
    GetWorld().RefreshTransforms();
    FWorldCommands::Select(Context.Select, *Root);
    return FCommandResult{.Message = FString::Format("Placed '{}', an instance of {}.", Root->GetName(),
                              FAssetCommands::GetContentPath(*Entry, *Context.Assets)),
        .Entity = *Root};
}
