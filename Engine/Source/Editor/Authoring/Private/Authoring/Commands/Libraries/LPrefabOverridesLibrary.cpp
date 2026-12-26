#include "Authoring/Commands/Libraries/LPrefabOverridesLibrary.h"

#include "Authoring/Commands/Objects/MWorldCommandRunner.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/Components/CBehaviorListComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Prefabs/Objects/MPrefabValues.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

TResult<int32> LPrefabOverridesLibrary::FollowPrefabs(TArrayView<MWorld* const> Worlds, const MComponentRegistry& Types,
    SPrefabLibrarySubsystem& Prefabs, FEntityId Exclude, const TFunction<TResult<int32>()>& ChangePrefabs, int32& OutFollowers)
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

TArray<FPrefabOverride> LPrefabOverridesLibrary::ListOverrides(
    FEntity Root, const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs)
{
    TArray<FPrefabOverride> Overrides;
    MPrefabValues Values(Prefabs, Types);
    for (const FEntity Member : Prefabs.FindInstanceEntities(Root))
    {
        const FEntity Base = Values.Find(Member.GetComponent<CPrefabLinkComponent>());
        if (Base.IsValid())
        {
            AddOverrides(Types, Member, Base, Member == Root, Overrides);
        }
    }
    return Overrides;
}

TMap<FEntityId, FEntityId> LPrefabOverridesLibrary::GetPrefabIds(SPrefabLibrarySubsystem& Prefabs, FAssetId Prefab, FEntityId RootId)
{
    TMap<FEntityId, FEntityId> Ids;
    const TMap<FEntityId, FEntityId> InstanceIds = Prefabs.GetInstanceIds(Prefab, RootId);
    for (const auto& [PrefabId, InstanceId] : InstanceIds)
    {
        Ids.Add(InstanceId, PrefabId);
    }
    return Ids;
}

void LPrefabOverridesLibrary::CopyComponents(
    const MComponentRegistry& Types, FEntity From, FEntity To, bool bKeepTransform, bool bAddMissing)
{
    for (const FComponentPart& Source : Types.GetParts(From))
    {
        const FComponentType& Type = *Source.Type;
        if (Type.Struct == &LReflectionLibrary::GetStruct<CNameComponent>() || (bKeepTransform && IsTransform(Type)))
        {
            continue;
        }
        const TOptional<FComponentPart> Own =
            bAddMissing ? Types.FindOrAddPart(To, Source.Key) : Types.FindPart(To, Source.Key);
        if (Own.IsSet())
        {
            (void)LPropertyTextLibrary::ReadOverDefaults(
                *Type.Struct, Own->Object, LPropertyTextLibrary::Write(*Type.Struct, Source.Object));
        }
    }
    To.MarkChanged();
    MComponentRegistry::ValidateBehaviors(To);
}

bool LPrefabOverridesLibrary::IsTransform(const FComponentType& Type)
{
    return Type.Struct == &LReflectionLibrary::GetStruct<CTransformComponent>();
}

void LPrefabOverridesLibrary::CaptureFollowers(MWorld& World, const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs,
    FEntityId Exclude, TArray<FFollower>& Followers)
{
    MPrefabValues Values(Prefabs, Types);
    const int32 First = Followers.Num();
    TSet<FEntityId> ChangedInside;
    World.Each<CPrefabLinkComponent>(
        [&Types, &Values, Exclude, &Followers, &ChangedInside](FEntity Other, const CPrefabLinkComponent& Link)
    {
        // An instance read without its prefab has no prefab values to compare
        const CUnreadObjectComponent* const Unread = Other.FindComponent<CUnreadObjectComponent>();
        const bool bLeftOut = Link.Root == Exclude || (Unread != nullptr && Unread->bPrefabMissing);
        const FEntity Base = bLeftOut ? FEntity() : Values.Find(Link);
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
                BasePart.IsSet() ? LPropertyTextLibrary::WriteDifferences(*Own.Type->Struct, Own.Object, BasePart->Object)
                                 : LPropertyTextLibrary::Write(*Own.Type->Struct, Own.Object));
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
            Follower.Object = LSceneLibrary::WriteObject(Follower.Entity, Types, &Prefabs);
        }
    }
}

void LPrefabOverridesLibrary::FollowEntities(const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs, const FFollower& Root)
{
    // Nothing is known of a prefab that was never read
    const FAssetId Prefab = Root.Link.Prefab;
    const TMap<FEntityId, FEntityId> Ids = Prefabs.GetInstanceIds(Prefab, Root.Link.Root);
    if (Ids.IsEmpty())
    {
        return;
    }
    MWorld& World = *Root.Entity.GetWorld();
    const TArray<FEntity> Gone = ReleaseGone(Root.Entity, Ids);
    const TUniquePtr<MWorld> Unread = ReadUnread(Types, Prefabs, Root, Ids);

    // The new entities, made as a new instance has them
    TArray<FEntity> Sources;
    TArray<FEntity> Members;
    for (const FString& Path : Prefabs.GetPaths(Prefab))
    {
        if (Path.IsEmpty())
        {
            continue;
        }
        const FEntity Source = Prefabs.FindPath(Prefab, Path);
        const FEntityId Id = SPrefabLibrarySubsystem::GetInstanceId(Root.Link.Root, Path);
        FEntity Member = World.FindById(Id);
        if (!Member.IsValid())
        {
            Member = World.CreateEntity(Source.GetName());
            Member.SetId(Id);
            CPrefabLinkComponent Link = Root.Link;
            Link.Path = Path;
            Member.AddComponent(MoveTemp(Link));
            const FEntity Changed = Unread ? Unread->FindById(Id) : FEntity();
            LSceneLibrary::CopyEntity(Changed.IsValid() ? Changed : Source, Member, Types, Ids);
        }
        Sources.Add(Source);
        Members.Add(Member);
    }

    // Under their parents in the prefab. Those that move are loose first, as two may change places
    TArray<FEntity> MovedSources;
    TArray<FEntity> Moved;
    for (int32 Index = 0; Index < Members.Num(); ++Index)
    {
        const FEntityId* const Parent = Ids.Find(Sources[Index].GetParent().GetId());
        if (Parent != nullptr && Members[Index].GetParent() != World.FindById(*Parent))
        {
            Members[Index].SetParent(FEntity());
            MovedSources.Add(Sources[Index]);
            Moved.Add(Members[Index]);
        }
    }
    LSceneLibrary::LinkParents(MovedSources, Moved, World, Ids);
    for (const FEntity Entity : Gone)
    {
        // One under another goes with it
        if (Entity.IsValid())
        {
            Entity.Destroy();
        }
    }
    if (!Gone.IsEmpty() && !Root.Object.IsEmpty())
    {
        Root.Entity.FindOrAddComponent<CUnreadObjectComponent>().Object = Root.Object;
    }
}

TArray<FEntity> LPrefabOverridesLibrary::ReleaseGone(FEntity Root, const TMap<FEntityId, FEntityId>& Ids)
{
    TSet<FEntityId> Wanted;
    for (const auto& [PrefabId, InstanceId] : Ids)
    {
        Wanted.Add(InstanceId);
    }

    // The inner entities of an instance are all under its root
    TArray<FEntity> Members = {Root};
    TArray<FEntity> Gone;
    TArray<FEntity> Released;
    for (int32 Index = 0; Index < Members.Num(); ++Index)
    {
        const FEntity Member = Members[Index];
        const bool bGone = !Wanted.Contains(Member.GetId());
        if (bGone)
        {
            Gone.Add(Member);
        }
        for (const FEntity Child : Member.GetChildren())
        {
            const CPrefabLinkComponent* const Link = Child.FindComponent<CPrefabLinkComponent>();
            if (Link != nullptr && Link->Root == Root.GetId())
            {
                Members.Add(Child);
            }
            else if (bGone && SPrefabLibrarySubsystem::IsSavedAsObject(Child))
            {
                Released.Add(Child);
            }
        }
    }
    for (const FEntity Entity : Released)
    {
        LLogLibrary::Warning(LSceneLibrary::LogScene, "'{}' was under '{}', which the prefab does not have now. It is under '{}' now.",
            Entity.GetName(), Entity.GetParent().GetName(), Root.GetName());
        MWorldCommandRunner::MoveUnder(Entity, Root);
    }
    return Gone;
}

TUniquePtr<MWorld> LPrefabOverridesLibrary::ReadUnread(const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs,
    const FFollower& Root, const TMap<FEntityId, FEntityId>& Ids)
{
    bool bWhole = true;
    for (const auto& [PrefabId, InstanceId] : Ids)
    {
        bWhole = bWhole && Root.Entity.GetWorld()->FindById(InstanceId).IsValid();
    }
    if (bWhole || !Root.Entity.HasComponent<CUnreadObjectComponent>() || Root.Object.IsEmpty())
    {
        return nullptr;
    }

    // With an entity in its parent's place, as the object names it
    TUniquePtr<MWorld> World = MWorld::Create();
    if (const FEntity Parent = Root.Entity.GetParent(); Parent.IsValid())
    {
        World->CreateEntity(Parent.GetName()).SetId(Parent.GetId());
    }
    const TArray<FString> Objects = {Root.Object};
    if (LSceneLibrary::ReadObjects(*World, Types, Objects, &Prefabs).IsError())
    {
        return nullptr;
    }
    return World;
}

void LPrefabOverridesLibrary::RestoreFollowers(
    const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs, const TArray<FFollower>& Followers)
{
    MPrefabValues Values(Prefabs, Types);
    for (const FFollower& Follower : Followers)
    {
        const FEntity Base = Values.Find(Follower.Link);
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
                (void)LPropertyTextLibrary::Read(*Own->Type->Struct, Own->Object, Difference);
            }
        }
        Follower.Entity.MarkChanged();
        MComponentRegistry::ValidateBehaviors(Follower.Entity);
    }
}

void LPrefabOverridesLibrary::FollowParts(const MComponentRegistry& Types, FEntity Base, const FFollower& Follower)
{
    // A root keeps the place that it has, also when the prefab has none now
    const FEntity Entity = Follower.Entity;
    const bool bKeepTransform = Follower.Link.Path.IsEmpty() && Entity.HasComponent<CTransformComponent>();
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
        TArray<TUniquePtr<BBehavior>>& Behaviors = Entity.EditComponent<CBehaviorListComponent>().Behaviors;
        for (int32 Index = Entity.GetBehaviors().Find(Types.FindPart(Entity, Part.Key)->Behavior); Index > Place; --Index)
        {
            std::swap(Behaviors[Index], Behaviors[Index - 1]);
        }
        ++Place;
    }
}

void LPrefabOverridesLibrary::AddOverrides(
    const MComponentRegistry& Types, FEntity Member, FEntity Base, bool bRoot, TArray<FPrefabOverride>& Overrides)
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
        if (Type.Struct == &LReflectionLibrary::GetStruct<CNameComponent>()
            || Type.Struct == &LReflectionLibrary::GetStruct<CPrefabLinkComponent>() || (bRoot && IsTransform(Type)))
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
            FString Own = LPropertyTextLibrary::WriteValue(Property, Property.GetAddress(Part.Object));
            FString Prefab = LPropertyTextLibrary::WriteValue(Property, Property.GetAddress(BasePart->Object));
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
