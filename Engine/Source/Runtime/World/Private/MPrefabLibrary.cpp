#include "World/MPrefabLibrary.h"

#include "MAssetRegistry.h"
#include "EAssetType.h"
#include "FileSystem/FPath.h"
#include "World/MComponentRegistry.h"
#include "World/Components.h"
#include "World/FScene.h"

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

FString MPrefabLibrary::MakePath(FEntity Entity, FEntityId PrefabRoot)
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
    const TResult<TArray<FEntity>> Entities = FScene::ReadObjects(*Into.World, Types, *Texts, this);
    Loading.Remove(Prefab);
    if (Entities.IsError())
    {
        return MakeError("'{}' cannot be read: {}", FPath::GetBaseFileName(*File), Entities.GetError().Message);
    }

    // A prefab has one root. A scene gets a new one, named after it, and leaves its settings behind
    FEntity Root;
    if (IsScene(Prefab))
    {
        Into.bScene = true;
        if (const FEntity Settings = FScene::FindSettings(*Into.World); Settings.IsValid())
        {
            Settings.Destroy();
        }
        Root = Into.World->CreateEntity(FPath::GetBaseFileName(*File));
        Root.SetId(FEntityId::New());
        Root.Add<FTransformComponent>();
        for (const FEntity Entity : *Entities)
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
        for (const FEntity Entity : *Entities)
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
    for (const FEntity Entity : Into.World->GetAuthoredEntities())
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
}

FEntity MPrefabLibrary::FindPath(FAssetId Prefab, FStringView Path)
{
    const FLoadedPrefab* const Found = Load(Prefab);
    const FEntity* const Entity = Found != nullptr ? Found->Paths.Find(FString(Path)) : nullptr;
    return Entity != nullptr ? *Entity : FEntity();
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

FString MPrefabLibrary::GetPathOf(FAssetId Prefab, FEntity Entity)
{
    const FEntity Root = FindPath(Prefab, "");
    return Root.IsValid() && Entity.IsValid() ? MakePath(Entity, Root.GetId()) : FString();
}

TResult<FEntity> MPrefabLibrary::Instantiate(MWorld& World, FAssetId Prefab, FEntity Parent, FEntityId RootId)
{
    const FLoadedPrefab* const Found = Load(Prefab);
    if (Found == nullptr)
    {
        return MakeError("{}", GetProblem(Prefab).GetValue());
    }
    const FEntityId Id = RootId.IsValid() ? RootId : FEntityId::New();

    // Each entity of the prefab as an object with its id in the instance; every mention of an old id follows, such as a parent or an entity reference
    TArray<FString> OldIds;
    TArray<FString> NewIds;
    for (const FString& Path : Found->PathList)
    {
        OldIds.Add(Found->Paths.Find(Path)->GetId().ToString());
        NewIds.Add(GetInstanceId(Id, Path).ToString());
    }
    TArray<FString> Texts;
    for (const FString& Path : Found->PathList)
    {
        FString Text = FScene::WriteEntity(*Found->Paths.Find(Path), Types);
        for (int32 Index = 0; Index < OldIds.Num(); ++Index)
        {
            Text = Text.Replace(OldIds[Index], NewIds[Index]);
        }
        Texts.Add(MoveTemp(Text));
    }
    const TResult<TArray<FEntity>> Made = FScene::ReadObjects(World, Types, Texts);
    if (Made.IsError())
    {
        return Made.GetError();
    }

    // Each entity knows its prefab, its place in it and its instance; the root, first by its empty path, goes under Parent
    for (int32 Index = 0; Index < Made->Num(); ++Index)
    {
        (*Made)[Index].Add<FPrefabLinkComponent>({.Prefab = Prefab, .Path = Found->PathList[Index], .Root = Id});
    }
    const FEntity Root = (*Made)[0];
    if (Parent.IsValid())
    {
        (void)Root.SetParent(Parent);
    }
    World.RefreshTransforms();
    return Root;
}

FEntity MPrefabLibrary::FindInstanceRoot(FEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.Find<FPrefabLinkComponent>() : nullptr;
    return Link != nullptr ? Entity.GetWorld()->FindById(Link->Root) : FEntity();
}

TArray<FEntity> MPrefabLibrary::GetInstanceEntities(FEntity Root)
{
    // The root, then the other entities of its instance, by path
    TArray<FEntity> Entities;
    const FPrefabLinkComponent* const Link = Root.IsValid() ? Root.Find<FPrefabLinkComponent>() : nullptr;
    if (Link == nullptr)
    {
        return Entities;
    }
    TArray<FString> Paths;
    TMap<FString, FEntity> ByPath;
    const FEntityId RootId = Root.GetId();
    Root.GetWorld()->Each<FPrefabLinkComponent>(
        [&Paths, &ByPath, RootId](FEntity Entity, FPrefabLinkComponent& EntityLink)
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

bool MPrefabLibrary::IsSavedAsObject(FEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.Find<FPrefabLinkComponent>() : nullptr;
    return Entity.IsValid() && Entity.GetId().IsValid() && (Link == nullptr || Link->Path.IsEmpty());
}
