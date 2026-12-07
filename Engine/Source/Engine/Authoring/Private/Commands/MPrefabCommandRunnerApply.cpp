#include "Commands/MPrefabCommandRunner.h"

#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"

TResult<int32> MPrefabCommandRunner::SavePrefab(const FString& File, MWorld& PrefabWorld) const
{
    int32 Written = 0;
    for (const MEntity Object : FScene::GetObjectEntities(PrefabWorld))
    {
        const FString Text = FScene::WriteObject(Object, *Context.Types, Context.Prefabs);
        if (const TResult<void> Saved = FFileSystem::WriteTextFile(FScene::GetObjectFile(File, Object.GetId()), Text);
            Saved.IsError())
        {
            return Saved.GetError();
        }
        ++Written;
    }
    return Written;
}

TResult<FCommandResult> MPrefabCommandRunner::Apply(const MCommandArguments& Arguments) const
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    if (Entity.IsError())
    {
        return Entity.GetError();
    }
    const MEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
    if (!Root.IsValid())
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }
    const FAssetId Prefab = Root.Get<FPrefabLinkComponent>().Prefab;
    if (Context.Prefabs->IsScene(Prefab))
    {
        return MakeError("'{}' is an instance of a scene: open that scene to change it.", Root.GetName());
    }
    const TResult<FString> File = Context.Prefabs->GetFile(Prefab);
    if (File.IsError())
    {
        return File.GetError();
    }
    MWorld* const PrefabWorld = Context.Prefabs->GetWorld(Prefab);
    if (PrefabWorld == nullptr)
    {
        return MakeError("{}", Context.Prefabs->GetProblem(Prefab).GetValue());
    }

    const TArray<FFollower> Followers = CaptureFollowers(GetWorld(), Root.GetId());
    const FString* const Path = Arguments.Find("path");
    if (Path != nullptr)
    {
        if (const TResult<void> Applied = ApplyProperty(*Entity, Prefab, *Path); Applied.IsError())
        {
            return Applied.GetError();
        }
    }
    else
    {
        ApplyInstance(Root, Prefab);
    }
    const TResult<int32> Written = SavePrefab(*File, *PrefabWorld);
    if (Written.IsError())
    {
        return Written.GetError();
    }
    Context.Prefabs->Forget();
    RestoreFollowers(GetWorld(), Followers);

    const int32 Others = Followers.Num();
    const FStringView OthersNoun = Others == 1 ? "entity" : "entities";
    if (Path != nullptr)
    {
        return FCommandResult{
            .Message = FString::Format("Applied {} of '{}' to its prefab; {} other {} follow it where they did not "
                                       "change it.",
                *Path, Entity->GetName(), Others, OthersNoun),
            .Entity = *Entity};
    }
    return FCommandResult{
        .Message = FString::Format("Applied '{}' to its prefab ({} {} written); {} other {} follow it where they did "
                                   "not change a value.",
            Root.GetName(), *Written, *Written == 1 ? "object" : "objects", Others, OthersNoun),
        .Entity = Root};
}

TResult<void> MPrefabCommandRunner::ApplyProperty(MEntity Entity, FAssetId Prefab, FStringView Path) const
{
    const MEntity Target = Context.Prefabs->FindPath(Prefab, Entity.Get<FPrefabLinkComponent>().Path);
    if (Target.IsValid() && Path == "Name")
    {
        Target.Edit<FNameComponent>().Name = FString(Entity.GetName());
        return {};
    }
    if (Target.IsValid() && Path == "Active")
    {
        Target.SetActive(Entity.IsActiveSelf());
        return {};
    }
    const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(*Context.Types, Entity, Path);
    if (Own.IsError())
    {
        return Own.GetError();
    }
    const TResult<FPropertyTarget> Into = Target.IsValid()
        ? FWorldCommands::FindProperty(*Context.Types, Target, Path)
        : TResult<FPropertyTarget>(MakeError("The prefab has no {}.", Path));
    if (Into.IsError())
    {
        return MakeError("The prefab has no {}.", Path);
    }
    FReflection::Copy(*Own->Property, Into->Object, Own->Object);
    Target.MarkChanged();
    return {};
}

void MPrefabCommandRunner::ApplyInstance(MEntity Root, FAssetId Prefab) const
{
    // References between the instance's entities follow into the prefab's ids
    TArray<FString> PrefabIds;
    TArray<FString> InstanceIds;
    GetIds(Prefab, Root.GetId(), PrefabIds, InstanceIds);
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
    {
        const MEntity Target = Context.Prefabs->FindPath(Prefab, Member.Get<FPrefabLinkComponent>().Path);
        if (!Target.IsValid())
        {
            continue;
        }
        CopyComponents(Member, Target, Member == Root, true, InstanceIds, PrefabIds);
        if (Member != Root)
        {
            Target.Edit<FNameComponent>().Name = FString(Member.GetName());
            Target.SetActive(Member.IsActiveSelf());
        }
    }
}

TResult<FCommandResult> MPrefabCommandRunner::Revert(const MCommandArguments& Arguments) const
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    if (Entity.IsError())
    {
        return Entity.GetError();
    }
    const FPrefabLinkComponent* const Link = Entity->Find<FPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }
    const MEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
    if (!Base.IsValid())
    {
        return MakeError("The prefab of '{}' cannot be found.", Entity->GetName());
    }
    GetTransactions().Modify(*Entity);
    if (const FString* const Path = Arguments.Find("path"))
    {
        return RevertProperty(*Entity, Base, *Path);
    }

    // Every component but a root's place, with the name and the switch of an entity inside the instance
    TArray<FString> PrefabIds;
    TArray<FString> InstanceIds;
    GetIds(Link->Prefab, Link->Root, PrefabIds, InstanceIds);
    const bool bRoot = Link->Path.IsEmpty();
    CopyComponents(Base, *Entity, bRoot, false, PrefabIds, InstanceIds);
    if (!bRoot)
    {
        Entity->Edit<FNameComponent>().Name = FString(Base.GetName());
        Entity->SetActive(Base.IsActiveSelf());
    }
    GetWorld().RefreshTransforms();
    return FCommandResult{
        .Message = FString::Format("Reverted '{}' to its prefab's values.", Entity->GetName()), .Entity = *Entity};
}

TResult<FCommandResult> MPrefabCommandRunner::RevertProperty(MEntity Entity, MEntity Base, FStringView Path) const
{
    const FCommandResult Reverted{
        .Message = FString::Format("Reverted {} of '{}' to the prefab's value.", Path, Entity.GetName()),
        .Entity = Entity};
    if (Path == "Name")
    {
        Entity.Edit<FNameComponent>().Name = FString(Base.GetName());
        return Reverted;
    }
    if (Path == "Active")
    {
        Entity.SetActive(Base.IsActiveSelf());
        return Reverted;
    }
    const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(*Context.Types, Entity, Path);
    if (Own.IsError())
    {
        return Own.GetError();
    }
    const TResult<FPropertyTarget> Prefab = FWorldCommands::FindProperty(*Context.Types, Base, Path);
    if (Prefab.IsError())
    {
        return MakeError("The prefab has no {}.", Path);
    }
    FReflection::Copy(*Own->Property, Own->Object, Prefab->Object);
    Entity.MarkChanged();
    GetWorld().RefreshTransforms();
    return Reverted;
}

TResult<FCommandResult> MPrefabCommandRunner::Unpack(const MCommandArguments& Arguments) const
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    if (Entity.IsError())
    {
        return Entity.GetError();
    }
    const MEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
    if (!Root.IsValid())
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }

    // One level: an entity of an instance nested in the prefab stays part of that instance; the rest become plain
    // entities
    const FAssetId Prefab = Root.Get<FPrefabLinkComponent>().Prefab;
    const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Root);
    int32 Plain = 0;
    for (const MEntity Member : Members)
    {
        const MEntity Inner = Context.Prefabs->FindPath(Prefab, Member.Get<FPrefabLinkComponent>().Path);
        const FPrefabLinkComponent* const InnerLink = Inner.IsValid() ? Inner.Find<FPrefabLinkComponent>() : nullptr;
        GetTransactions().Modify(Member);
        if (InnerLink == nullptr)
        {
            Member.Remove<FPrefabLinkComponent>();
            ++Plain;
            continue;
        }
        const FString NestedRoot = Context.Prefabs->GetPathOf(Prefab, Inner.GetWorld()->FindById(InnerLink->Root));
        Member.Edit<FPrefabLinkComponent>() = FPrefabLinkComponent{.Prefab = InnerLink->Prefab,
            .Path = InnerLink->Path,
            .Root = MPrefabLibrary::GetInstanceId(Root.GetId(), NestedRoot)};
    }
    const int32 Nested = Members.Num() - Plain;
    const FStringView PlainNoun = Plain == 1 ? "entity" : "entities";
    if (Nested == 0)
    {
        return FCommandResult{.Message = FString::Format("Unpacked '{}': its {} {} no longer follow the prefab.",
                                  Root.GetName(), Plain, PlainNoun),
            .Entity = Root};
    }
    return FCommandResult{
        .Message = FString::Format(
            "Unpacked '{}': {} {} no longer follow the prefab; {} stay part of the instances it held.", Root.GetName(),
            Plain, PlainNoun, Nested),
        .Entity = Root};
}
