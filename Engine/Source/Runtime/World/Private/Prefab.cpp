#include "World/Prefab.h"

#include "AssetRegistry.h"
#include "AssetType.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/Scene.h"

MPrefabLibrary::MPrefabLibrary(const MAssetRegistry& InAssets, const MComponentRegistry& InTypes)
    : Assets(InAssets), Types(InTypes), Sources(MWorld::Create())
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
    if (Entry->Type != EAssetType::Prefab)
    {
        return MakeError("'{}' is not a prefab.", Entry->SourcePath);
    }
    return Entry->SourcePath;
}

TResult<void> MPrefabLibrary::Load(FAssetId Prefab)
{
    if (Loaded.Find(Prefab) != nullptr)
    {
        return {};
    }
    const TResult<FString> File = GetFile(Prefab);
    if (File.IsError())
    {
        return File.GetError();
    }
    TResult<TArray<FString>> Texts = FScene::ReadObjectFiles(*File);
    if (Texts.IsError())
    {
        return Texts.GetError();
    }
    TResult<TArray<FEntity>> Entities = FScene::ReadObjects(*Sources, Types, *Texts);
    if (Entities.IsError())
    {
        return MakeError("The prefab {} cannot be read: {}", *File, Entities.GetError().Message);
    }
    Loaded.Add(Prefab, FLoadedPrefab{.Texts = Texts.StealValue(), .Entities = Entities.StealValue()});
    return {};
}

void MPrefabLibrary::Forget(FAssetId Prefab)
{
    if (FLoadedPrefab* const Found = Loaded.Find(Prefab))
    {
        for (const FEntity Entity : Found->Entities)
        {
            if (Entity.IsValid())
            {
                Entity.Destroy();
            }
        }
        Loaded.Remove(Prefab);
    }
}

FEntity MPrefabLibrary::FindSource(FAssetId Prefab, FEntityId Source)
{
    if (!Prefab.IsValid() || !Source.IsValid() || Load(Prefab).IsError())
    {
        return FEntity();
    }
    return Sources->FindById(Source);
}

TResult<TArray<FString>> MPrefabLibrary::GetObjects(FAssetId Prefab)
{
    if (const TResult<void> Read = Load(Prefab); Read.IsError())
    {
        return Read.GetError();
    }
    return Loaded.Find(Prefab)->Texts;
}

TResult<FEntity> MPrefabLibrary::Instantiate(MWorld& World, FAssetId Prefab, FEntity Parent)
{
    const TResult<TArray<FString>> Objects = GetObjects(Prefab);
    if (Objects.IsError())
    {
        return Objects.GetError();
    }
    if (Objects->IsEmpty())
    {
        return MakeError("The prefab {} has no objects.", Prefab.ToString());
    }

    // New ids for every object, also where the objects name each other, such as a child's parent
    TArray<FString> Texts = *Objects;
    TArray<FEntityId> SourceIds;
    for (const FEntity Source : Loaded.Find(Prefab)->Entities)
    {
        SourceIds.Add(Source.GetId());
    }
    for (const FEntityId Source : SourceIds)
    {
        const FString NewId = FEntityId::New().ToString();
        for (FString& Text : Texts)
        {
            Text = Text.Replace(Source.ToString(), NewId);
        }
    }
    TResult<TArray<FEntity>> Made = FScene::ReadObjects(World, Types, Texts);
    if (Made.IsError())
    {
        return Made.GetError();
    }

    // Each entity remembers the object it came from; the root goes under Parent
    FEntity Root;
    for (int32 Index = 0; Index < Made->Num(); ++Index)
    {
        const FEntity Entity = (*Made)[Index];
        Entity.Add<FPrefabLinkComponent>({.Prefab = Prefab, .Source = SourceIds[Index]});
        if (!Entity.GetParent().IsValid() || !Made->Contains(Entity.GetParent()))
        {
            Root = Root.IsValid() ? Root : Entity;
        }
    }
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
    if (Link == nullptr)
    {
        return FEntity();
    }
    FEntity Root = Entity;
    for (FEntity Parent = Entity.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
    {
        const FPrefabLinkComponent* const ParentLink = Parent.Find<FPrefabLinkComponent>();
        if (ParentLink == nullptr || ParentLink->Prefab != Link->Prefab)
        {
            break;
        }
        Root = Parent;
    }
    return Root;
}

TArray<FEntity> MPrefabLibrary::GetInstanceEntities(FEntity Root)
{
    // The root, then the entities linked to the same prefab whose instance root it is
    TArray<FEntity> Entities;
    const FPrefabLinkComponent* const Link = Root.IsValid() ? Root.Find<FPrefabLinkComponent>() : nullptr;
    if (Link == nullptr)
    {
        return Entities;
    }
    Entities.Add(Root);
    const FAssetId Prefab = Link->Prefab;
    Root.GetWorld()->Each<FPrefabLinkComponent>(
        [&Entities, Root, Prefab](FEntity Entity, FPrefabLinkComponent& EntityLink)
        {
            if (Entity != Root && EntityLink.Prefab == Prefab && FindInstanceRoot(Entity) == Root)
            {
                Entities.Add(Entity);
            }
        });
    return Entities;
}
