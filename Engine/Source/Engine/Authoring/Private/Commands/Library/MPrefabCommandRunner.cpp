#include "Commands/Library/MPrefabCommandRunner.h"

#include "Commands/Library/FWorldCommands.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"

TResult<MEntity> MPrefabCommandRunner::GetEntity(const MCommandArguments& Arguments, FStringView Input) const
{
    const FString* const Reference = Arguments.Find(Input);
    if (Reference == nullptr)
    {
        return MakeError("Name the entity with --{}.", Input);
    }
    return FWorldCommands::FindEntity(GetWorld(), *Reference);
}

TArray<MEntity> MPrefabCommandRunner::GetHierarchy(MEntity Root) const
{
    TArray<MEntity> Entities{Root};
    for (const MEntity Entity : GetWorld().GetAuthoredEntities())
    {
        for (MEntity Parent = Entity.GetParent(); Parent.IsValid() && Entity != Root; Parent = Parent.GetParent())
        {
            if (Parent == Root)
            {
                Entities.Add(Entity);
                break;
            }
        }
    }
    return Entities;
}

void MPrefabCommandRunner::GetIds(
    FAssetId Prefab, FEntityId RootId, TArray<FString>& PrefabIds, TArray<FString>& InstanceIds) const
{
    for (const FString& Path : Context.Prefabs->GetPaths(Prefab))
    {
        PrefabIds.Add(Context.Prefabs->FindPath(Prefab, Path).GetId().ToString());
        InstanceIds.Add(MPrefabLibrary::GetInstanceId(RootId, Path).ToString());
    }
}

FString MPrefabCommandRunner::SwapIds(FString Text, const TArray<FString>& FromIds, const TArray<FString>& ToIds)
{
    for (int32 Index = 0; Index < FromIds.Num(); ++Index)
    {
        Text = Text.Replace(FromIds[Index], ToIds[Index]);
    }
    return Text;
}

void MPrefabCommandRunner::CopyComponents(MEntity From, MEntity To, bool bKeepTransform, bool bAddMissing,
    const TArray<FString>& FromIds, const TArray<FString>& ToIds) const
{
    for (const FComponentPart& Source : Context.Types->GetParts(From))
    {
        const FComponentType& Type = *Source.Type;
        if (Type.Struct == &FReflection::GetStruct<FNameComponent>() || (bKeepTransform && IsTransform(Type)))
        {
            continue;
        }
        const TOptional<FComponentPart> Own =
            bAddMissing ? Context.Types->FindOrAddPart(To, Source.Key) : Context.Types->FindPart(To, Source.Key);
        if (!Own.IsSet())
        {
            continue;
        }
        for (const FPropertyInfo& Property : Type.Struct->Properties)
        {
            FReflection::ResetToDefault(*Type.Struct, Property, Own->Object);
        }
        const FString Text = SwapIds(FPropertyText::Write(*Type.Struct, Source.Object), FromIds, ToIds);
        (void)FPropertyText::Read(*Type.Struct, Own->Object, Text);
    }
    To.MarkChanged();
    MComponentRegistry::Validate(To);
}

TArray<FPrefabOverride> MPrefabCommandRunner::ListOverrides(MEntity Root) const
{
    TArray<FPrefabOverride> Overrides;
    const FPrefabLinkComponent* const RootLink = Root.Find<FPrefabLinkComponent>();
    if (RootLink == nullptr)
    {
        return Overrides;
    }

    // The prefab's references between its entities name the instance's entities, so they compare equal
    TArray<FString> PrefabIds;
    TArray<FString> InstanceIds;
    GetIds(RootLink->Prefab, Root.GetId(), PrefabIds, InstanceIds);
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
    {
        const MEntity Base = Context.Prefabs->FindPath(RootLink->Prefab, Member.Get<FPrefabLinkComponent>().Path);
        if (Base.IsValid())
        {
            AddOverrides(Member, Base, Member == Root, PrefabIds, InstanceIds, Overrides);
        }
    }
    return Overrides;
}

void MPrefabCommandRunner::AddOverrides(MEntity Member, MEntity Base, bool bRoot, const TArray<FString>& PrefabIds,
    const TArray<FString>& InstanceIds, TArray<FPrefabOverride>& Overrides) const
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
    for (const FComponentPart& Part : Context.Types->GetParts(Member))
    {
        const FComponentType& Type = *Part.Type;
        if (Type.Struct == &FReflection::GetStruct<FNameComponent>()
            || Type.Struct == &FReflection::GetStruct<FPrefabLinkComponent>() || (bRoot && IsTransform(Type)))
        {
            continue;
        }
        const TOptional<FComponentPart> BasePart = Context.Types->FindPart(Base, Part.Key);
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
                FPropertyText::WriteValue(Property, Property.GetAddress(BasePart->Object)), PrefabIds, InstanceIds);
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

TArray<MPrefabCommandRunner::FFollower> MPrefabCommandRunner::CaptureFollowers(MWorld& World, FEntityId Exclude) const
{
    TArray<FFollower> Followers;
    World.Each<FPrefabLinkComponent>([this, Exclude, &Followers](MEntity Other, const FPrefabLinkComponent& Link)
    {
        const MEntity Base = Link.Root != Exclude ? Context.Prefabs->FindPath(Link.Prefab, Link.Path) : MEntity();
        if (!Base.IsValid())
        {
            return;
        }
        FFollower Follower{.Entity = Other, .Link = Link, .Keys = {}, .Differences = {}};
        for (const FComponentPart& Own : Context.Types->GetParts(Other))
        {
            if (const TOptional<FComponentPart> BasePart = Context.Types->FindPart(Base, Own.Key))
            {
                Follower.Keys.Add(Own.Key);
                Follower.Differences.Add(
                    FPropertyText::WriteDifferences(*Own.Type->Struct, Own.Object, BasePart->Object));
            }
        }
        Followers.Add(MoveTemp(Follower));
    });
    return Followers;
}

void MPrefabCommandRunner::RestoreFollowers(MWorld& World, const TArray<FFollower>& Followers) const
{
    for (const FFollower& Follower : Followers)
    {
        const MEntity Base = Context.Prefabs->FindPath(Follower.Link.Prefab, Follower.Link.Path);
        if (!Base.IsValid() || !Follower.Entity.IsValid())
        {
            continue;
        }
        TArray<FString> PrefabIds;
        TArray<FString> InstanceIds;
        GetIds(Follower.Link.Prefab, Follower.Link.Root, PrefabIds, InstanceIds);
        CopyComponents(Base, Follower.Entity, Follower.Link.Path.IsEmpty(), false, PrefabIds, InstanceIds);
        for (int32 Index = 0; Index < Follower.Keys.Num(); ++Index)
        {
            const TOptional<FComponentPart> Own = Context.Types->FindPart(Follower.Entity, Follower.Keys[Index]);
            if (Own.IsSet() && !Follower.Differences[Index].IsEmpty())
            {
                (void)FPropertyText::Read(*Own->Type->Struct, Own->Object, Follower.Differences[Index]);
            }
        }
        Follower.Entity.MarkChanged();
        MComponentRegistry::Validate(Follower.Entity);
    }
    World.RefreshTransforms();
}

void MPrefabCommandRunner::RegisterCommands(MCommands& Commands, const TSharedPtr<MPrefabCommandRunner>& Runner)
{
    const TFunction<bool()>& CanEdit = Runner->Context.CanEdit;
    const FCommandInput Entity{
        .Name = "entity", .Type = "entity", .bRequired = true, .Description = "The entity's name, or # and its number"};
    Commands.Register({.Id = "prefab.create",
        .Title = "Make Prefab",
        .Category = "Prefab",
        .Description = "Makes a prefab from an entity and the entities under it, in Content/Prefabs; they become its "
                       "first instance. Instances under it nest in the prefab, and an instance's root makes a variant "
                       "of its prefab.",
        .Inputs = {Entity,
            {.Name = "name", .Type = "FString", .Description = "The prefab's name; left out, the entity's"},
            {.Name = "folder", .Type = "folder in Content", .Description = "Left out, Prefabs"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Create)});
    Commands.Register({.Id = "prefab.place",
        .Title = "Place Prefab",
        .Category = "Prefab",
        .Description = "Places an instance of a prefab, or of a scene: its entities, which follow it, under a new root "
                       "named after the scene.",
        .Inputs = {{.Name = "prefab",
                       .Type = "asset id or path",
                       .bRequired = true,
                       .Description = "A prefab or a scene, such as Prefabs/Rock or Scenes/Arena"},
            {.Name = "location", .Type = "FVector"},
            {.Name = "parent", .Type = "entity"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Place)});
    Commands.Register({.Id = "prefab.apply",
        .Title = "Apply Overrides to Prefab",
        .Category = "Prefab",
        .Description = "Writes an instance's values into its prefab, or one property of an entity with --path; every "
                       "other instance follows them where it did not change a value itself. The prefab's files "
                       "change, which undo does not take back.",
        .Inputs = {Entity,
            {.Name = "path",
                .Type = "property path",
                .Description = "Such as Sprite.Tint; left out, every value of the instance"}},
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Apply)});
    Commands.Register({.Id = "prefab.revert",
        .Title = "Revert to Prefab",
        .Category = "Prefab",
        .Description = "Takes an entity of an instance back to its prefab's values: every value but a root's place, "
                       "or one property with --path.",
        .Inputs = {Entity,
            {.Name = "path", .Type = "property path", .Description = "Such as Sprite.Tint; left out, every value"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Revert)});
    Commands.Register({.Id = "prefab.unpack",
        .Title = "Unpack Prefab",
        .Category = "Prefab",
        .Description = "Makes an instance's entities plain entities, which no longer follow the prefab; the instances "
                       "it held stay instances.",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = MCommands::Bind(Runner, &MPrefabCommandRunner::Unpack)});
}
