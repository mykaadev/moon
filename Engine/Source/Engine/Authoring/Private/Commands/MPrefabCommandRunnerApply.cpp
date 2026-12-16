#include "Commands/MPrefabCommandRunner.h"

#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FPrefabInstances.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"

TResult<void> MPrefabCommandRunner::SavePrefab(const FString& File, MWorld& PrefabWorld) const
{
    for (const MEntity Object : FScene::GetObjectEntities(PrefabWorld))
    {
        const FString Text = FScene::WriteObject(Object, *Context.Types, Context.Prefabs);
        ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(FScene::GetObjectFile(File, Object.GetId()), Text));
    }
    return {};
}

TResult<TArray<MPrefabCommandRunner::FFileEdit>> MPrefabCommandRunner::FindEdits(
    const FString& File, MWorld& PrefabWorld) const
{
    TArray<FFileEdit> Edits;
    for (const MEntity Object : FScene::GetObjectEntities(PrefabWorld))
    {
        FFileEdit Edit;
        Edit.Path = FScene::GetObjectFile(File, Object.GetId());
        TResult<FString> Before = FFileSystem::ReadTextFile(Edit.Path);
        ENGINE_RETURN_IF_ERROR(Before);
        Edit.Before = Before.StealValue();
        Edit.After = FScene::WriteObject(Object, *Context.Types, Context.Prefabs);
        if (Edit.Before != Edit.After)
        {
            Edits.Add(MoveTemp(Edit));
        }
    }
    return Edits;
}

TResult<void> MPrefabCommandRunner::CheckWhole(MEntity Entity)
{
    const MEntity Root = MPrefabLibrary::FindInstanceRoot(Entity);
    const FUnreadObjectComponent* const Unread =
        Root.IsValid() ? Root.FindComponent<FUnreadObjectComponent>() : nullptr;
    if (Unread != nullptr && Unread->bPrefabMissing)
    {
        return MakeError("'{}' was opened without its prefab, so only its root is here. Open it again once the prefab "
                         "is back.",
            Root.GetName());
    }
    return {};
}

TResult<void> MPrefabCommandRunner::CheckEdits(const TArray<FFileEdit>& Edits, bool bBack)
{
    for (const FFileEdit& Edit : Edits)
    {
        const TResult<FString> Text = FFileSystem::ReadTextFile(Edit.Path);
        if (Text.IsError() || *Text != (bBack ? Edit.After : Edit.Before))
        {
            return MakeError("'{}' changed since the instance was applied to its prefab. Writing the prefab now would "
                             "lose that change, so nothing is changed.",
                Edit.Path);
        }
    }
    return {};
}

TResult<void> MPrefabCommandRunner::WriteEdits(const TArray<FFileEdit>& Edits, bool bBack)
{
    for (int32 Index = 0; Index < Edits.Num(); ++Index)
    {
        const TResult<void> Written =
            FFileSystem::WriteTextFile(Edits[Index].Path, bBack ? Edits[Index].Before : Edits[Index].After);
        if (Written.IsOk())
        {
            continue;
        }
        for (int32 Earlier = 0; Earlier < Index; ++Earlier)
        {
            (void)FFileSystem::WriteTextFile(Edits[Earlier].Path, bBack ? Edits[Earlier].After : Edits[Earlier].Before);
        }
        return Written;
    }
    return {};
}

TArray<MWorld*> MPrefabCommandRunner::GetFollowingWorlds(const FPrefabCommandContext& InContext, MWorld& World)
{
    TArray<MWorld*> Worlds{&World};
    const TArray<MSceneDocument*> Documents =
        InContext.GetDocuments ? InContext.GetDocuments() : TArray<MSceneDocument*>();
    for (const MSceneDocument* const Document : Documents)
    {
        Worlds.AddUnique(&Document->GetWorld());
    }
    return Worlds;
}

TResult<FCommandResult> MPrefabCommandRunner::Apply(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const MEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
    if (!Root.IsValid())
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }
    const FAssetId Prefab = Root.GetComponent<FPrefabLinkComponent>().Prefab;
    if (Context.Prefabs->IsScene(Prefab))
    {
        return MakeError("'{}' is an instance of a scene: open that scene to change it.", Root.GetName());
    }
    if (const FAssetEntry* const Entry = Context.Assets->FindAsset(Prefab))
    {
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    }
    ENGINE_RETURN_IF_ERROR(CheckWhole(Root));
    const TResult<FString> File = Context.Prefabs->GetFile(Prefab);
    ENGINE_RETURN_IF_ERROR(File);
    MWorld* const PrefabWorld = Context.Prefabs->GetWorld(Prefab);
    if (PrefabWorld == nullptr)
    {
        return FError{Context.Prefabs->GetProblem(Prefab).GetValue()};
    }

    // Undo takes the world's other instances back as they are now
    GetWorld().Each<FPrefabLinkComponent>([this, Root](MEntity Other, const FPrefabLinkComponent& Link)
    {
        if (Link.Root != Root.GetId())
        {
            GetTransactions().Modify(Other);
        }
    });

    // Every other instance takes the prefab's new values and keeps its own
    const FString* const Path = Arguments.FindArgument("path");
    int32 Others = 0;
    TArray<FFileEdit> Edits;
    const TArray<MWorld*> Worlds = GetFollowingWorlds(Context, GetWorld());
    const TResult<int32> Written = FPrefabInstances::FollowPrefabs(Worlds, *Context.Types, *Context.Prefabs,
        Root.GetId(),
        [this, Path, &Entity, Root, Prefab, &File, PrefabWorld, &Edits]() -> TResult<int32>
    {
        if (Path == nullptr)
        {
            ApplyInstance(Root, Prefab);
        }
        else
        {
            ENGINE_RETURN_IF_ERROR(ApplyProperty(*Entity, Prefab, *Path));
        }
        TResult<TArray<FFileEdit>> Found = FindEdits(*File, *PrefabWorld);
        ENGINE_RETURN_IF_ERROR(Found);
        Edits = Found.StealValue();
        ENGINE_RETURN_IF_ERROR(WriteEdits(Edits, false));
        return Edits.Num();
    },
        Others);
    ENGINE_RETURN_IF_ERROR(Written);
    if (!Edits.IsEmpty())
    {
        GetTransactions().AddStep(MakeFileStep(Root.GetId(), MoveTemp(Edits)));
    }

    const FStringView OthersNoun = Others == 1 ? "entity" : "entities";
    if (Path != nullptr)
    {
        return FCommandResult{
            .Message = FString::Format("Applied {} of '{}' to its prefab; {} other {} follow it where they did not "
                                       "change it.",
                *Path, Entity->GetName(), Others, OthersNoun),
            .Entity = Entity->GetNumber()};
    }
    return FCommandResult{
        .Message = FString::Format("Applied '{}' to its prefab ({} {} written); {} other {} follow it where they did "
                                   "not change a value.",
            Root.GetName(), *Written, *Written == 1 ? "object" : "objects", Others, OthersNoun),
        .Entity = Root.GetNumber()};
}

FTransactionStep MPrefabCommandRunner::MakeFileStep(FEntityId Applied, TArray<FFileEdit> Edits) const
{
    // The applied instance keeps its values either way: they are the prefab's or its own again
    const auto Write = [Context = Context, World = &GetWorld(), Applied, Edits = MoveTemp(Edits)](
                           bool bBack) -> TResult<void>
    {
        // Checked before anything follows, so a change that another program made stays
        ENGINE_RETURN_IF_ERROR(CheckEdits(Edits, bBack));
        const auto WriteFiles = [&Edits, bBack]() -> TResult<int32>
        {
            ENGINE_RETURN_IF_ERROR(WriteEdits(Edits, bBack));
            return Edits.Num();
        };
        const TArray<MWorld*> Worlds = GetFollowingWorlds(Context, *World);
        int32 Followers = 0;
        ENGINE_RETURN_IF_ERROR(FPrefabInstances::FollowPrefabs(
            Worlds, *Context.Types, *Context.Prefabs, Applied, WriteFiles, Followers));
        return {};
    };
    FTransactionStep Step;
    Step.Undo = [Write]()
    {
        return Write(true);
    };
    Step.Redo = [Write]()
    {
        return Write(false);
    };
    return Step;
}

TResult<void> MPrefabCommandRunner::ApplyProperty(MEntity Entity, FAssetId Prefab, FStringView Path) const
{
    const MEntity Target = Context.Prefabs->FindPath(Prefab, Entity.GetComponent<FPrefabLinkComponent>().Path);
    if (Target.IsValid() && Path == "Name")
    {
        Target.SetName(Entity.GetName());
        return {};
    }
    if (Target.IsValid() && Path == "Active")
    {
        Target.SetActive(Entity.IsActiveSelf());
        return {};
    }
    const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(*Context.Types, Entity, Path);
    ENGINE_RETURN_IF_ERROR(Own);
    if (!Target.IsValid())
    {
        return MakeError("The prefab has no {}.", Path);
    }
    const TResult<FPropertyTarget> Into = FWorldCommands::FindProperty(*Context.Types, Target, Path);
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
    const TMap<FString, FString> InstanceToPrefab =
        FPrefabInstances::GetIds(*Context.Prefabs, Prefab, Root.GetId(), true);
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
    {
        const MEntity Target = Context.Prefabs->FindPath(Prefab, Member.GetComponent<FPrefabLinkComponent>().Path);
        if (!Target.IsValid())
        {
            continue;
        }
        FPrefabInstances::CopyComponents(*Context.Types, Member, Target, Member == Root, true, InstanceToPrefab);
        if (Member != Root)
        {
            Target.SetName(Member.GetName());
            Target.SetActive(Member.IsActiveSelf());
        }
    }
}

TResult<FCommandResult> MPrefabCommandRunner::Revert(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FPrefabLinkComponent* const Link = Entity->FindComponent<FPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }
    ENGINE_RETURN_IF_ERROR(CheckWhole(*Entity));
    const MEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
    if (!Base.IsValid())
    {
        return MakeError("The prefab of '{}' cannot be found.", Entity->GetName());
    }
    GetTransactions().Modify(*Entity);
    if (const FString* const Path = Arguments.FindArgument("path"))
    {
        return RevertProperty(*Entity, Base, *Path);
    }

    // Every component but a root's place, with the name and the switch of an entity inside the instance
    const bool bRoot = Link->Path.IsEmpty();
    FPrefabInstances::CopyComponents(*Context.Types, Base, *Entity, bRoot, false,
        FPrefabInstances::GetIds(*Context.Prefabs, Link->Prefab, Link->Root, false));
    if (!bRoot)
    {
        Entity->SetName(Base.GetName());
        Entity->SetActive(Base.IsActiveSelf());
    }
    GetWorld().RefreshTransforms();
    return FCommandResult{
        .Message = FString::Format("Reverted '{}' to its prefab's values.", Entity->GetName()), .Entity = Entity->GetNumber()};
}

TResult<FCommandResult> MPrefabCommandRunner::RevertProperty(MEntity Entity, MEntity Base, FStringView Path) const
{
    const FCommandResult Reverted{
        .Message = FString::Format("Reverted {} of '{}' to the prefab's value.", Path, Entity.GetName()),
        .Entity = Entity.GetNumber()};
    if (Path == "Name")
    {
        Entity.SetName(Base.GetName());
        return Reverted;
    }
    if (Path == "Active")
    {
        Entity.SetActive(Base.IsActiveSelf());
        return Reverted;
    }
    const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(*Context.Types, Entity, Path);
    ENGINE_RETURN_IF_ERROR(Own);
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

TResult<FCommandResult> MPrefabCommandRunner::Unpack(const MCommandArguments& Arguments)
{
    const TResult<MEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const MEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
    if (!Root.IsValid())
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }

    ENGINE_RETURN_IF_ERROR(CheckWhole(Root));

    // One level: an entity of an instance nested in the prefab stays part of that instance;
    // the rest become plain entities
    const FAssetId Prefab = Root.GetComponent<FPrefabLinkComponent>().Prefab;
    const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Root);
    int32 Plain = 0;
    for (const MEntity Member : Members)
    {
        const MEntity Inner = Context.Prefabs->FindPath(Prefab, Member.GetComponent<FPrefabLinkComponent>().Path);
        const FPrefabLinkComponent* const InnerLink = Inner.IsValid() ? Inner.FindComponent<FPrefabLinkComponent>() : nullptr;
        GetTransactions().Modify(Member);
        if (InnerLink == nullptr)
        {
            Member.RemoveComponent<FPrefabLinkComponent>();
            ++Plain;
            continue;
        }
        const FString NestedRoot = Context.Prefabs->GetPathOf(Prefab, Inner.GetWorld()->FindById(InnerLink->Root));
        Member.EditComponent<FPrefabLinkComponent>() = FPrefabLinkComponent{.Prefab = InnerLink->Prefab,
            .Path = InnerLink->Path,
            .Root = MPrefabLibrary::GetInstanceId(Root.GetId(), NestedRoot)};
    }

    // The changes to entities that the prefab does not have are named by their paths in it
    if (Root.HasComponent<FUnreadObjectComponent>())
    {
        Root.EditComponent<FUnreadObjectComponent>().Object.Clear();
    }
    const int32 Nested = Members.Num() - Plain;
    const FStringView PlainNoun = Plain == 1 ? "entity" : "entities";
    if (Nested == 0)
    {
        return FCommandResult{.Message = FString::Format("Unpacked '{}': its {} {} no longer follow the prefab.",
                                  Root.GetName(), Plain, PlainNoun),
            .Entity = Root.GetNumber()};
    }
    return FCommandResult{
        .Message = FString::Format(
            "Unpacked '{}': {} {} no longer follow the prefab; {} stay part of the instances it held.", Root.GetName(),
            Plain, PlainNoun, Nested),
        .Entity = Root.GetNumber()};
}
