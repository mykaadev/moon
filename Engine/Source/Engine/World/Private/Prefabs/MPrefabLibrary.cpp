#include "Prefabs/MPrefabLibrary.h"

#include "Assets/Library/FAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"

MPrefabLibrary::MPrefabLibrary(const MAssetRegistry& InAssets, const MComponentRegistry& InTypes)
    : Assets(InAssets), Types(InTypes)
{
}

MPrefabLibrary::~MPrefabLibrary() = default;

FString MPrefabLibrary::MakePrefabFileText()
{
    return FString::Format("[Prefab]\nFormat = {}\n", FileFormat);
}

TResult<FString> MPrefabLibrary::GetFile(FAssetId Prefab) const
{
    const FAssetEntry* const Entry = Assets.Find(Prefab);
    if (Entry == nullptr)
    {
        return MakeError("No asset has the id {}.", Prefab.ToString());
    }
    if (Entry->Type != EAssetType::Prefab && Entry->Type != EAssetType::Scene)
    {
        return MakeError("'{}' is neither a prefab nor a scene.", Entry->SourcePath);
    }
    return Entry->SourcePath;
}

bool MPrefabLibrary::IsScene(FAssetId Prefab) const
{
    const FAssetEntry* const Entry = Assets.Find(Prefab);
    return Entry != nullptr && Entry->Type == EAssetType::Scene;
}

FString MPrefabLibrary::MakePath(MEntity Entity, FEntityId PrefabRoot)
{
    // The root is empty; an entity of a nested instance is that instance's root, then its path there
    if (Entity.GetId() == PrefabRoot)
    {
        return FString();
    }
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return Entity.GetId().ToString();
    }
    if (Link->Root == PrefabRoot)
    {
        return Link->Path;
    }
    return Link->Path.IsEmpty() ? Link->Root.ToString() : FString::Format("{}_{}", Link->Root.ToString(), Link->Path);
}

FEntityId MPrefabLibrary::GetInstanceId(FEntityId RootId, FStringView Path)
{
    return Path.IsEmpty() ? RootId : FEntityId::Derive(RootId, Path);
}

TResult<void> MPrefabLibrary::Read(FAssetId Prefab, FLoadedPrefab& Into)
{
    const TResult<FString> File = GetFile(Prefab);
    if (File.IsError())
    {
        return File.GetError();
    }
    const TResult<TArray<FString>> Texts = FScene::ReadObjectFiles(*File);
    if (Texts.IsError())
    {
        return Texts.GetError();
    }

    // The objects, with the instances among them made through this library
    Loading.Add(Prefab);
    const TResult<TArray<MEntity>> Entities = FScene::ReadObjects(*Into.World, Types, *Texts, this);
    Loading.Remove(Prefab);
    if (Entities.IsError())
    {
        return MakeError("'{}' cannot be read: {}", FPath::GetBaseFileName(*File), Entities.GetError().Message);
    }

    // A prefab has one root. A scene gets a new one, named after it, and leaves its settings behind
    MEntity Root;
    if (IsScene(Prefab))
    {
        Into.bScene = true;
        if (const MEntity Settings = FScene::FindSettings(*Into.World); Settings.IsValid())
        {
            Settings.Destroy();
        }
        Root = Into.World->CreateEntity(FPath::GetBaseFileName(*File));
        Root.SetId(FEntityId::New());
        Root.Add<FTransformComponent>();
        for (const MEntity Entity : *Entities)
        {
            if (Entity.IsValid() && !Entity.GetParent().IsValid())
            {
                Entity.SetFolder("");
                (void)Entity.SetParent(Root);
            }
        }
    }
    else
    {
        for (const MEntity Entity : *Entities)
        {
            if (Entity.GetParent().IsValid())
            {
                continue;
            }
            if (Root.IsValid())
            {
                return MakeError("'{}' has two roots, '{}' and '{}': a prefab has one.", FPath::GetBaseFileName(*File), Root.GetName(), Entity.GetName());
            }
            Root = Entity;
        }
        if (!Root.IsValid())
        {
            return MakeError("'{}' has no objects.", FPath::GetBaseFileName(*File));
        }
    }
    for (const MEntity Entity : Into.World->GetAuthoredEntities())
    {
        const FString Path = MakePath(Entity, Root.GetId());
        Into.Paths.Add(Path, Entity);
        Into.PathList.Add(Path);
    }
    Into.PathList.Sort();
    Into.World->RefreshTransforms();
    return {};
}

MPrefabLibrary::FLoadedPrefab* MPrefabLibrary::Load(FAssetId Prefab)
{
    if (FLoadedPrefab* const Found = Loaded.Find(Prefab))
    {
        return Found->Problem.IsEmpty() ? Found : nullptr;
    }
    if (!Prefab.IsValid() || Loading.Contains(Prefab))
    {
        return nullptr;
    }
    FLoadedPrefab Made;
    Made.World = MWorld::Create();
    if (const TResult<void> Done = Read(Prefab, Made); Done.IsError())
    {
        Made.Problem = Done.GetError().Message;
    }
    Loaded.Add(Prefab, MoveTemp(Made));
    FLoadedPrefab* const Found = Loaded.Find(Prefab);
    return Found->Problem.IsEmpty() ? Found : nullptr;
}

TOptional<FString> MPrefabLibrary::GetProblem(FAssetId Prefab)
{
    if (Loading.Contains(Prefab))
    {
        return FString::Format("The prefab {} holds an instance of itself.", Prefab.ToString());
    }
    if (Load(Prefab) != nullptr)
    {
        return {};
    }
    const FLoadedPrefab* const Found = Loaded.Find(Prefab);
    return Found != nullptr ? Found->Problem : FString::Format("No prefab has the id {}.", Prefab.ToString());
}

void MPrefabLibrary::Forget()
{
    Loaded.Clear();
    ++ForgetCount;
}

void MPrefabLibrary::ForgetChanged()
{
    for (const FFileChange& Change : Assets.GetChangedFiles())
    {
        if (Change.Path.EndsWith(".toml") || Change.Path.EndsWith(".prefab") || Change.Path.EndsWith(".scene"))
        {
            Forget();
            return;
        }
    }
}

MEntity MPrefabLibrary::FindPath(FAssetId Prefab, FStringView Path)
{
    const FLoadedPrefab* const Found = Load(Prefab);
    const MEntity* const Entity = Found != nullptr ? Found->Paths.Find(FString(Path)) : nullptr;
    return Entity != nullptr ? *Entity : MEntity();
}

TArray<FString> MPrefabLibrary::GetPaths(FAssetId Prefab)
{
    const FLoadedPrefab* const Found = Load(Prefab);
    return Found != nullptr ? Found->PathList : TArray<FString>();
}

MWorld* MPrefabLibrary::GetWorld(FAssetId Prefab)
{
    FLoadedPrefab* const Found = Load(Prefab);
    return Found != nullptr ? Found->World.Get() : nullptr;
}

FString MPrefabLibrary::GetPathOf(FAssetId Prefab, MEntity Entity)
{
    const MEntity Root = FindPath(Prefab, "");
    return Root.IsValid() && Entity.IsValid() ? MakePath(Entity, Root.GetId()) : FString();
}

TResult<MEntity> MPrefabLibrary::Instantiate(MWorld& World, FAssetId Prefab, MEntity Parent, FEntityId RootId)
{
    const FLoadedPrefab* const Found = Load(Prefab);
    if (Found == nullptr)
    {
        return MakeError("{}", GetProblem(Prefab).GetValue());
    }
    const FEntityId Id = RootId.IsValid() ? RootId : FEntityId::New();

    if (World.FindById(Id).IsValid())
    {
        return MakeError("An entity already has the id {}.", Id.ToString());
    }

    // Each entity of the prefab gets its id in the instance; references between them follow
    TMap<FEntityId, FEntityId> Ids;
    for (const FString& Path : Found->PathList)
    {
        Ids.Add(Found->Paths.Find(Path)->GetId(), GetInstanceId(Id, Path));
    }

    // Each entity is copied with its components, and knows its prefab, its place in it and its instance
    TArray<MEntity> Made;
    for (const FString& Path : Found->PathList)
    {
        const MEntity Source = *Found->Paths.Find(Path);
        const MEntity Entity = World.CreateEntity(Source.GetName());
        Entity.SetId(*Ids.Find(Source.GetId()));
        Entity.SetFolder(Source.GetFolder());
        Entity.SetActive(Source.IsActiveSelf());
        Types.CopyParts(Source, Entity, Ids);
        Entity.Add<FPrefabLinkComponent>({.Prefab = Prefab, .Path = Path, .Root = Id});
        Made.Add(Entity);
    }

    // Then the parents inside the instance, and each entity's check of its values
    for (int32 Index = 0; Index < Made.Num(); ++Index)
    {
        const MEntity SourceParent = Found->Paths.Find(Found->PathList[Index])->GetParent();
        const FEntityId* const ParentId = SourceParent.IsValid() ? Ids.Find(SourceParent.GetId()) : nullptr;
        if (ParentId != nullptr)
        {
            (void)Made[Index].SetParent(World.FindById(*ParentId));
        }
        MComponentRegistry::Validate(Made[Index]);
    }

    // The root, first by its empty path, goes under Parent
    const MEntity Root = Made[0];
    if (Parent.IsValid())
    {
        (void)Root.SetParent(Parent);
    }
    World.RefreshTransforms();
    return Root;
}

MEntity MPrefabLibrary::FindInstanceRoot(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.Find<FPrefabLinkComponent>() : nullptr;
    return Link != nullptr ? Entity.GetWorld()->FindById(Link->Root) : MEntity();
}

TArray<MEntity> MPrefabLibrary::GetInstanceEntities(MEntity Root)
{
    // The root, then the other entities of its instance, by path
    TArray<MEntity> Entities;
    const FPrefabLinkComponent* const Link = Root.IsValid() ? Root.Find<FPrefabLinkComponent>() : nullptr;
    if (Link == nullptr)
    {
        return Entities;
    }
    TArray<FString> Paths;
    TMap<FString, MEntity> ByPath;
    const FEntityId RootId = Root.GetId();
    Root.GetWorld()->Each<FPrefabLinkComponent>(
        [&Paths, &ByPath, RootId](MEntity Entity, const FPrefabLinkComponent& EntityLink)
        {
            if (EntityLink.Root == RootId)
            {
                Paths.Add(EntityLink.Path);
                ByPath.Add(EntityLink.Path, Entity);
            }
        });
    Paths.Sort();
    for (const FString& Path : Paths)
    {
        Entities.Add(*ByPath.Find(Path));
    }
    return Entities;
}

bool MPrefabLibrary::IsSavedAsObject(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.Find<FPrefabLinkComponent>() : nullptr;
    return Entity.IsValid() && Entity.GetId().IsValid() && (Link == nullptr || Link->Path.IsEmpty());
}
