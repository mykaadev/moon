#include "Commands/Library/FPrefabInstances.h"

#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"

TResult<int32> FPrefabInstances::FollowPrefabs(TArrayView<MWorld* const> Worlds, const MComponentRegistry& Types,
    MPrefabLibrary& Prefabs, FEntityId Exclude, const TFunction<TResult<int32>()>& ChangePrefabs, int32& OutFollowers)
{
    TArray<FFollower> Followers;
    for (MWorld* const World : Worlds)
    {
        CaptureFollowers(*World, Types, Prefabs, Exclude, Followers);
    }
    const TResult<int32> Changed = ChangePrefabs();
    Prefabs.Forget();
    RestoreFollowers(Types, Prefabs, Followers);
    for (MWorld* const World : Worlds)
    {
        World->RefreshTransforms();
    }
    OutFollowers = Followers.Num();
    return Changed;
}

TArray<FPrefabOverride> FPrefabInstances::ListOverrides(
    MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    TArray<FPrefabOverride> Overrides;
    const FPrefabLinkComponent* const RootLink = Root.FindComponent<FPrefabLinkComponent>();
    if (RootLink == nullptr)
    {
        return Overrides;
    }

    // The prefab's references between its entities name the instance's entities, so they compare equal
    const TMap<FString, FString> PrefabToInstance = GetIds(Prefabs, RootLink->Prefab, Root.GetId(), false);
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
    {
        const MEntity Base = Prefabs.FindPath(RootLink->Prefab, Member.GetComponent<FPrefabLinkComponent>().Path);
        if (Base.IsValid())
        {
            AddOverrides(Types, Member, Base, Member == Root, PrefabToInstance, Overrides);
        }
    }
    return Overrides;
}

TMap<FString, FString> FPrefabInstances::GetIds(
    MPrefabLibrary& Prefabs, FAssetId Prefab, FEntityId RootId, bool bToPrefab)
{
    TMap<FString, FString> Ids;
    for (const FString& Path : Prefabs.GetPaths(Prefab))
    {
        FString PrefabId = Prefabs.FindPath(Prefab, Path).GetId().ToString();
        FString InstanceId = MPrefabLibrary::GetInstanceId(RootId, Path).ToString();
        if (bToPrefab)
        {
            Ids.Add(MoveTemp(InstanceId), MoveTemp(PrefabId));
        }
        else
        {
            Ids.Add(MoveTemp(PrefabId), MoveTemp(InstanceId));
        }
    }
    return Ids;
}

void FPrefabInstances::CopyComponents(const MComponentRegistry& Types, MEntity From, MEntity To, bool bKeepTransform,
    bool bAddMissing, const TMap<FString, FString>& Ids)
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
            const FString Text = SwapIds(FPropertyText::Write(*Type.Struct, Source.Object), Ids);
            (void)FPropertyText::ReadOverDefaults(*Type.Struct, Own->Object, Text);
        }
    }
    To.MarkChanged();
    MComponentRegistry::ValidateBehaviors(To);
}

bool FPrefabInstances::IsTransform(const FComponentType& Type)
{
    return Type.Struct == &FReflection::GetStruct<FTransformComponent>();
}

void FPrefabInstances::CaptureFollowers(MWorld& World, const MComponentRegistry& Types, MPrefabLibrary& Prefabs,
    FEntityId Exclude, TArray<FFollower>& Followers)
{
    World.Each<FPrefabLinkComponent>(
        [&Types, &Prefabs, Exclude, &Followers](MEntity Other, const FPrefabLinkComponent& Link)
    {
        // An instance read without its prefab has no prefab values to compare
        const FUnreadObjectComponent* const Unread = Other.FindComponent<FUnreadObjectComponent>();
        const bool bLeftOut = Link.Root == Exclude || (Unread != nullptr && Unread->bPrefabMissing);
        const MEntity Base = bLeftOut ? MEntity() : Prefabs.FindPath(Link.Prefab, Link.Path);
        if (!Base.IsValid())
        {
            return;
        }
        FFollower Follower;
        Follower.Entity = Other;
        Follower.Link = Link;
        Follower.bFollowsName = !Link.Path.IsEmpty() && Other.GetName() == Base.GetName();
        Follower.bFollowsActive = !Link.Path.IsEmpty() && Other.IsActiveSelf() == Base.IsActiveSelf();
        for (const FComponentPart& Own : Types.GetParts(Other))
        {
            if (const TOptional<FComponentPart> BasePart = Types.FindPart(Base, Own.Key))
            {
                Follower.Differences.Add(
                    Own.Key, FPropertyText::WriteDifferences(*Own.Type->Struct, Own.Object, BasePart->Object));
            }
        }
        Followers.Add(MoveTemp(Follower));
    });
}

void FPrefabInstances::RestoreFollowers(
    const MComponentRegistry& Types, MPrefabLibrary& Prefabs, const TArray<FFollower>& Followers)
{
    for (const FFollower& Follower : Followers)
    {
        const MEntity Base = Prefabs.FindPath(Follower.Link.Prefab, Follower.Link.Path);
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
        const TMap<FString, FString> PrefabToInstance =
            GetIds(Prefabs, Follower.Link.Prefab, Follower.Link.Root, false);
        CopyComponents(Types, Base, Follower.Entity, Follower.Link.Path.IsEmpty(), false, PrefabToInstance);
        for (const auto& [Key, Difference] : Follower.Differences)
        {
            const TOptional<FComponentPart> Own = Types.FindPart(Follower.Entity, Key);
            if (Own.IsSet() && !Difference.IsEmpty())
            {
                (void)FPropertyText::Read(*Own->Type->Struct, Own->Object, Difference);
            }
        }
        Follower.Entity.MarkChanged();
        MComponentRegistry::ValidateBehaviors(Follower.Entity);
    }
}

void FPrefabInstances::AddOverrides(const MComponentRegistry& Types, MEntity Member, MEntity Base, bool bRoot,
    const TMap<FString, FString>& PrefabToInstance, TArray<FPrefabOverride>& Overrides)
{
    if (!bRoot && Member.GetName() != Base.GetName())
    {
        Overrides.Add({.Entity = Member,
            .Path = "Name",
            .PrefabValue = FString(Base.GetName()),
            .InstanceValue = FString(Member.GetName())});
    }
    if (!bRoot && Member.IsActiveSelf() != Base.IsActiveSelf())
    {
        Overrides.Add({.Entity = Member,
            .Path = "Active",
            .PrefabValue = Base.IsActiveSelf() ? "true" : "false",
            .InstanceValue = Member.IsActiveSelf() ? "true" : "false"});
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
            Overrides.Add({.Entity = Member, .Path = Part.Key, .InstanceValue = "added"});
            continue;
        }
        for (const FPropertyInfo& Property : Type.Struct->Properties)
        {
            if (Property.bTransient)
            {
                continue;
            }
            const FString Own = FPropertyText::WriteValue(Property, Property.GetAddress(Part.Object));
            const FString Prefab = SwapIds(
                FPropertyText::WriteValue(Property, Property.GetAddress(BasePart->Object)), PrefabToInstance);
            if (Own != Prefab)
            {
                Overrides.Add({.Entity = Member,
                    .Path = FString::Format("{}.{}", Part.Key, Property.Name),
                    .PrefabValue = Prefab,
                    .InstanceValue = Own});
            }
        }
    }
}

FString FPrefabInstances::SwapIds(FString Text, const TMap<FString, FString>& Ids)
{
    for (const auto& [From, To] : Ids)
    {
        Text = Text.Replace(From, To);
    }
    return Text;
}
