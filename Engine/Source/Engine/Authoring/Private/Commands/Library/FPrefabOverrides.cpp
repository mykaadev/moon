#include "Commands/Library/FPrefabOverrides.h"

#include "Commands/MWorldCommandRunner.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Prefabs/MPrefabValues.h"
#include "Reflection/Library/FPropertyText.h"
#include "Scenes/Library/FScene.h"
#include "World/Data/FBehaviorListComponent.h"

TResult<int32> FPrefabOverrides::FollowPrefabs(TArrayView<MWorld* const> Worlds, const MComponentRegistry& Types,
    MPrefabLibrary& Prefabs, FEntityId Exclude, const TFunction<TResult<int32>()>& ChangePrefabs, int32& OutFollowers)
{
    TArray<FFollower> Followers;
    for (MWorld* const World : Worlds)
    {
        CaptureFollowers(*World, Types, Prefabs, Exclude, Followers);
    }
    const TResult<int32> Changed = ChangePrefabs();
    Prefabs.Forget();
    for (const FFollower& Follower : Followers)
    {
        if (Follower.Link.Path.IsEmpty())
        {
            FollowEntities(Types, Prefabs, Follower);
        }
    }
    RestoreFollowers(Types, Prefabs, Followers);
    for (MWorld* const World : Worlds)
    {
        World->RefreshTransforms();
    }
    OutFollowers = Followers.Num();
    return Changed;
}

TArray<FPrefabOverride> FPrefabOverrides::ListOverrides(
    MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    TArray<FPrefabOverride> Overrides;
    MPrefabValues Values(Prefabs, Types);
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
    {
        const MEntity Base = Values.Find(Member.GetComponent<FPrefabLinkComponent>());
        if (Base.IsValid())
        {
            AddOverrides(Types, Member, Base, Member == Root, Overrides);
        }
    }
    return Overrides;
}

TMap<FEntityId, FEntityId> FPrefabOverrides::GetPrefabIds(MPrefabLibrary& Prefabs, FAssetId Prefab, FEntityId RootId)
{
    TMap<FEntityId, FEntityId> Ids;
    const TMap<FEntityId, FEntityId> InstanceIds = Prefabs.GetInstanceIds(Prefab, RootId);
    for (const auto& [PrefabId, InstanceId] : InstanceIds)
    {
        Ids.Add(InstanceId, PrefabId);
    }
    return Ids;
}

void FPrefabOverrides::CopyComponents(
    const MComponentRegistry& Types, MEntity From, MEntity To, bool bKeepTransform, bool bAddMissing)
{
    for (const FComponentPart& Source : Types.GetParts(From))
    {
        const FComponentType& Type = *Source.Type;
        if (Type.Struct == &FReflection::GetStruct<FNameComponent>() || (bKeepTransform && IsTransform(Type)))
        {
            continue;
        }
        const TOptional<FComponentPart> Own =
            bAddMissing ? Types.FindOrAddPart(To, Source.Key) : Types.FindPart(To, Source.Key);
        if (Own.IsSet())
        {
            (void)FPropertyText::ReadOverDefaults(
                *Type.Struct, Own->Object, FPropertyText::Write(*Type.Struct, Source.Object));
        }
    }
    To.MarkChanged();
    MComponentRegistry::ValidateBehaviors(To);
}

bool FPrefabOverrides::IsTransform(const FComponentType& Type)
{
    return Type.Struct == &FReflection::GetStruct<FTransformComponent>();
}

void FPrefabOverrides::CaptureFollowers(MWorld& World, const MComponentRegistry& Types, MPrefabLibrary& Prefabs,
    FEntityId Exclude, TArray<FFollower>& Followers)
{
    MPrefabValues Values(Prefabs, Types);
    const int32 First = Followers.Num();
    TSet<FEntityId> ChangedInside;
    World.Each<FPrefabLinkComponent>(
        [&Types, &Values, Exclude, &Followers, &ChangedInside](MEntity Other, const FPrefabLinkComponent& Link)
    {
        // An instance read without its prefab has no prefab values to compare
        const FUnreadObjectComponent* const Unread = Other.FindComponent<FUnreadObjectComponent>();
        const bool bLeftOut = Link.Root == Exclude || (Unread != nullptr && Unread->bPrefabMissing);
        const MEntity Base = bLeftOut ? MEntity() : Values.Find(Link);
        if (!Base.IsValid())
        {
            return;
        }
        FFollower Follower;
        Follower.Entity = Other;
        Follower.Link = Link;
        Follower.bFollowsName = !Link.Path.IsEmpty() && Other.GetName() == Base.GetName();
        Follower.bFollowsActive = !Link.Path.IsEmpty() && Other.IsActiveSelf() == Base.IsActiveSelf();
        bool bChangedInside = Link.Path.IsEmpty() ? Unread != nullptr && !Unread->Object.IsEmpty()
                                                  : !Follower.bFollowsName || !Follower.bFollowsActive;
        for (const FComponentPart& Own : Types.GetParts(Other))
        {
            const TOptional<FComponentPart> BasePart = Types.FindPart(Base, Own.Key);
            if (BasePart.IsSet())
            {
                Follower.PrefabParts.Add(Own.Key);
            }
            Follower.Differences.Add(Own.Key,
                BasePart.IsSet() ? FPropertyText::WriteDifferences(*Own.Type->Struct, Own.Object, BasePart->Object)
                                 : FPropertyText::Write(*Own.Type->Struct, Own.Object));
            bChangedInside = bChangedInside
                || (!Link.Path.IsEmpty() && (!BasePart.IsSet() || !Follower.Differences.Find(Own.Key)->IsEmpty()));
        }
        if (bChangedInside)
        {
            ChangedInside.Add(Link.Root);
        }
        Followers.Add(MoveTemp(Follower));
    });

    // The prefab may lose an entity that the instance changes; the instance's file keeps those changes
    for (int32 Index = First; Index < Followers.Num(); ++Index)
    {
        FFollower& Follower = Followers[Index];
        if (Follower.Link.Path.IsEmpty() && ChangedInside.Contains(Follower.Link.Root))
        {
            Follower.Object = FScene::WriteObject(Follower.Entity, Types, &Prefabs);
        }
    }
}

void FPrefabOverrides::FollowEntities(const MComponentRegistry& Types, MPrefabLibrary& Prefabs, const FFollower& Root)
{
    // Nothing is known of a prefab that was never read
    const FAssetId Prefab = Root.Link.Prefab;
    const TMap<FEntityId, FEntityId> Ids = Prefabs.GetInstanceIds(Prefab, Root.Link.Root);
    if (Ids.IsEmpty())
    {
        return;
    }
    MWorld& World = *Root.Entity.GetWorld();
    const TArray<MEntity> Gone = ReleaseGone(Root.Entity, Ids);
    const TUniquePtr<MWorld> Unread = ReadUnread(Types, Prefabs, Root, Ids);

    // The new entities, made as a new instance has them
    TArray<MEntity> Sources;
    TArray<MEntity> Members;
    for (const FString& Path : Prefabs.GetPaths(Prefab))
    {
        if (Path.IsEmpty())
        {
            continue;
        }
        const MEntity Source = Prefabs.FindPath(Prefab, Path);
        const FEntityId Id = MPrefabLibrary::GetInstanceId(Root.Link.Root, Path);
        MEntity Member = World.FindById(Id);
        if (!Member.IsValid())
        {
            Member = World.CreateEntity(Source.GetName());
            Member.SetId(Id);
            FPrefabLinkComponent Link = Root.Link;
            Link.Path = Path;
            Member.AddComponent(MoveTemp(Link));
            const MEntity Changed = Unread ? Unread->FindById(Id) : MEntity();
            FScene::CopyEntity(Changed.IsValid() ? Changed : Source, Member, Types, Ids);
        }
        Sources.Add(Source);
        Members.Add(Member);
    }

    // Under their parents in the prefab. Those that move are loose first, as two may change places
    TArray<MEntity> MovedSources;
    TArray<MEntity> Moved;
    for (int32 Index = 0; Index < Members.Num(); ++Index)
    {
        const FEntityId* const Parent = Ids.Find(Sources[Index].GetParent().GetId());
        if (Parent != nullptr && Members[Index].GetParent() != World.FindById(*Parent))
        {
            Members[Index].SetParent(MEntity());
            MovedSources.Add(Sources[Index]);
            Moved.Add(Members[Index]);
        }
    }
    FScene::LinkParents(MovedSources, Moved, World, Ids);
    for (const MEntity Entity : Gone)
    {
        // One under another goes with it
        if (Entity.IsValid())
        {
            Entity.Destroy();
        }
    }
    if (!Gone.IsEmpty() && !Root.Object.IsEmpty())
    {
        Root.Entity.FindOrAddComponent<FUnreadObjectComponent>().Object = Root.Object;
    }
}

TArray<MEntity> FPrefabOverrides::ReleaseGone(MEntity Root, const TMap<FEntityId, FEntityId>& Ids)
{
    TSet<FEntityId> Wanted;
    for (const auto& [PrefabId, InstanceId] : Ids)
    {
        Wanted.Add(InstanceId);
    }

    // The inner entities of an instance are all under its root
    TArray<MEntity> Members = {Root};
    TArray<MEntity> Gone;
    TArray<MEntity> Released;
    for (int32 Index = 0; Index < Members.Num(); ++Index)
    {
        const MEntity Member = Members[Index];
        const bool bGone = !Wanted.Contains(Member.GetId());
        if (bGone)
        {
            Gone.Add(Member);
        }
        for (const MEntity Child : Member.GetChildren())
        {
            const FPrefabLinkComponent* const Link = Child.FindComponent<FPrefabLinkComponent>();
            if (Link != nullptr && Link->Root == Root.GetId())
            {
                Members.Add(Child);
            }
            else if (bGone && MPrefabLibrary::IsSavedAsObject(Child))
            {
                Released.Add(Child);
            }
        }
    }
    for (const MEntity Entity : Released)
    {
        FLog::Warning(FScene::LogScene, "'{}' was under '{}', which the prefab does not have now. It is under '{}' now.",
            Entity.GetName(), Entity.GetParent().GetName(), Root.GetName());
        MWorldCommandRunner::MoveUnder(Entity, Root);
    }
    return Gone;
}

TUniquePtr<MWorld> FPrefabOverrides::ReadUnread(const MComponentRegistry& Types, MPrefabLibrary& Prefabs,
    const FFollower& Root, const TMap<FEntityId, FEntityId>& Ids)
{
    bool bWhole = true;
    for (const auto& [PrefabId, InstanceId] : Ids)
    {
        bWhole = bWhole && Root.Entity.GetWorld()->FindById(InstanceId).IsValid();
    }
    if (bWhole || !Root.Entity.HasComponent<FUnreadObjectComponent>() || Root.Object.IsEmpty())
    {
        return nullptr;
    }

    // With an entity in its parent's place, as the object names it
    TUniquePtr<MWorld> World = MWorld::Create();
    if (const MEntity Parent = Root.Entity.GetParent(); Parent.IsValid())
    {
        World->CreateEntity(Parent.GetName()).SetId(Parent.GetId());
    }
    const TArray<FString> Objects = {Root.Object};
    if (FScene::ReadObjects(*World, Types, Objects, &Prefabs).IsError())
    {
        return nullptr;
    }
    return World;
}

void FPrefabOverrides::RestoreFollowers(
    const MComponentRegistry& Types, MPrefabLibrary& Prefabs, const TArray<FFollower>& Followers)
{
    MPrefabValues Values(Prefabs, Types);
    for (const FFollower& Follower : Followers)
    {
        const MEntity Base = Values.Find(Follower.Link);
        if (!Base.IsValid() || !Follower.Entity.IsValid())
        {
            continue;
        }
        if (Follower.bFollowsName)
        {
            Follower.Entity.SetName(Base.GetName());
        }
        if (Follower.bFollowsActive)
        {
            Follower.Entity.SetActive(Base.IsActiveSelf());
        }
        FollowParts(Types, Base, Follower);

        // A part that only the follower has was not touched, and may have another key now
        for (const auto& [Key, Difference] : Follower.Differences)
        {
            const TOptional<FComponentPart> Own =
                Types.FindPart(Base, Key).IsSet() ? Types.FindPart(Follower.Entity, Key) : TOptional<FComponentPart>();
            if (Own.IsSet() && !Difference.IsEmpty())
            {
                (void)FPropertyText::Read(*Own->Type->Struct, Own->Object, Difference);
            }
        }
        Follower.Entity.MarkChanged();
        MComponentRegistry::ValidateBehaviors(Follower.Entity);
    }
}

void FPrefabOverrides::FollowParts(const MComponentRegistry& Types, MEntity Base, const FFollower& Follower)
{
    // A root keeps the place that it has, also when the prefab has none now
    const MEntity Entity = Follower.Entity;
    const bool bKeepTransform = Follower.Link.Path.IsEmpty() && Entity.HasComponent<FTransformComponent>();
    for (const FComponentPart& Own : Types.GetParts(Entity))
    {
        if (Follower.PrefabParts.Contains(Own.Key) && !Types.FindPart(Base, Own.Key).IsSet()
            && !(bKeepTransform && IsTransform(*Own.Type)))
        {
            MComponentRegistry::RemovePart(Entity, Own);
        }
    }
    CopyComponents(Types, Base, Entity, bKeepTransform, true);

    // The prefab's behaviors run first and in its order, as when the scene opens
    int32 Place = 0;
    for (const FComponentPart& Part : Types.GetParts(Base))
    {
        if (Part.Behavior == nullptr)
        {
            continue;
        }
        TArray<TUniquePtr<MBehavior>>& Behaviors = Entity.EditComponent<FBehaviorListComponent>().Behaviors;
        for (int32 Index = Entity.GetBehaviors().Find(Types.FindPart(Entity, Part.Key)->Behavior); Index > Place; --Index)
        {
            std::swap(Behaviors[Index], Behaviors[Index - 1]);
        }
        ++Place;
    }
}

void FPrefabOverrides::AddOverrides(
    const MComponentRegistry& Types, MEntity Member, MEntity Base, bool bRoot, TArray<FPrefabOverride>& Overrides)
{
    if (!bRoot && Member.GetName() != Base.GetName())
    {
        FPrefabOverride Name;
        Name.Entity = Member;
        Name.Path = "Name";
        Name.PrefabValue = FString(Base.GetName());
        Name.InstanceValue = FString(Member.GetName());
        Overrides.Add(MoveTemp(Name));
    }
    if (!bRoot && Member.IsActiveSelf() != Base.IsActiveSelf())
    {
        FPrefabOverride Active;
        Active.Entity = Member;
        Active.Path = "Active";
        Active.PrefabValue = Base.IsActiveSelf() ? "true" : "false";
        Active.InstanceValue = Member.IsActiveSelf() ? "true" : "false";
        Overrides.Add(MoveTemp(Active));
    }
    for (const FComponentPart& Part : Types.GetParts(Member))
    {
        const FComponentType& Type = *Part.Type;
        if (Type.Struct == &FReflection::GetStruct<FNameComponent>()
            || Type.Struct == &FReflection::GetStruct<FPrefabLinkComponent>() || (bRoot && IsTransform(Type)))
        {
            continue;
        }
        const TOptional<FComponentPart> BasePart = Types.FindPart(Base, Part.Key);
        if (!BasePart.IsSet() || BasePart->Object == nullptr)
        {
            FPrefabOverride Added;
            Added.Entity = Member;
            Added.Path = Part.Key;
            Added.InstanceValue = "added";
            Overrides.Add(MoveTemp(Added));
            continue;
        }
        for (const FPropertyInfo& Property : Type.Struct->Properties)
        {
            if (Property.bTransient)
            {
                continue;
            }
            FString Own = FPropertyText::WriteValue(Property, Property.GetAddress(Part.Object));
            FString Prefab = FPropertyText::WriteValue(Property, Property.GetAddress(BasePart->Object));
            if (Own != Prefab)
            {
                FPrefabOverride Changed;
                Changed.Entity = Member;
                Changed.Path = FString::Format("{}.{}", Part.Key, Property.Name);
                Changed.PrefabValue = MoveTemp(Prefab);
                Changed.InstanceValue = MoveTemp(Own);
                Overrides.Add(MoveTemp(Changed));
            }
        }
    }
}
