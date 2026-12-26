#include "Authoring/Commands/Objects/MPrefabCommandRunner.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LPrefabOverridesLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Prefabs/Objects/MPrefabValues.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

TResult<void> MPrefabCommandRunner::SavePrefab(const FString& Entities, MWorld& PrefabWorld) const
{
    for (const FEntity Object : LSceneLibrary::GetObjectEntities(PrefabWorld))
    {
        const FString Text = LSceneLibrary::WriteObject(Object, *Context.Types, Context.Prefabs);
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(LSceneLibrary::GetEntityFile(Entities, Object.GetId()), Text));
    }
    return {};
}

TResult<TArray<FFileEdit>> MPrefabCommandRunner::FindEdits(
    const FString& Entities, MWorld& PrefabWorld) const
{
    TArray<FFileEdit> Edits;
    for (const FEntity Object : LSceneLibrary::GetObjectEntities(PrefabWorld))
    {
        FFileEdit Edit;
        Edit.Path = LSceneLibrary::GetEntityFile(Entities, Object.GetId());
        TResult<FString> Before = LFileSystemLibrary::ReadTextFile(Edit.Path);
        ENGINE_RETURN_IF_ERROR(Before);
        Edit.Before = Before.StealValue();
        Edit.After = LSceneLibrary::WriteObject(Object, *Context.Types, Context.Prefabs);
        if (Edit.Before != Edit.After)
        {
            Edits.Add(MoveTemp(Edit));
        }
    }
    return Edits;
}

TResult<void> MPrefabCommandRunner::CheckWhole(FEntity Entity)
{
    const FEntity Root = SPrefabLibrarySubsystem::FindInstanceRoot(Entity);
    const CUnreadObjectComponent* const Unread =
        Root.IsValid() ? Root.FindComponent<CUnreadObjectComponent>() : nullptr;
    if (Unread != nullptr && Unread->bPrefabMissing)
    {
        return MakeError("'{}' was opened without its prefab, so only its root is here. Open it again once the prefab "
                         "is back.",
            Root.GetName());
    }
    return {};
}

TArray<MWorld*> MPrefabCommandRunner::GetFollowingWorlds(const FAuthoringCommandContext& InContext, MWorld& World)
{
    TArray<MWorld*> Worlds = {&World};
    const TArray<MSceneDocument*> Documents =
        InContext.GetDocuments ? InContext.GetDocuments() : TArray<MSceneDocument*>();
    for (const MSceneDocument* const Document : Documents)
    {
        Worlds.AddUnique(&Document->GetWorld());
    }
    return Worlds;
}

TResult<FCommandResult> MPrefabCommandRunner::Apply(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FEntity Root = SPrefabLibrarySubsystem::FindInstanceRoot(*Entity);
    if (!Root.IsValid())
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }
    const FAssetId Prefab = Root.GetComponent<CPrefabLinkComponent>().Prefab;
    if (Context.Prefabs->IsScene(Prefab))
    {
        return MakeError("'{}' is an instance of a scene: open that scene to change it.", Root.GetName());
    }
    if (const FAssetEntry* const Entry = Context.Assets->FindAsset(Prefab))
    {
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    }
    ENGINE_RETURN_IF_ERROR(CheckWhole(Root));
    const TResult<FString> File = Context.Prefabs->GetEntitiesDirectory(Prefab);
    ENGINE_RETURN_IF_ERROR(File);
    MWorld* const PrefabWorld = Context.Prefabs->GetWorld(Prefab);
    if (PrefabWorld == nullptr)
    {
        return FError(Context.Prefabs->GetProblem(Prefab).GetValue());
    }

    // Undo takes the world's other instances back as they are now
    GetWorld().Each<CPrefabLinkComponent>([this, Root](FEntity Other, const CPrefabLinkComponent& Link)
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
    const TResult<int32> Written = LPrefabOverridesLibrary::FollowPrefabs(Worlds, *Context.Types, *Context.Prefabs,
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
        ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::Write(Edits, false));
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
        const FString Message = FString::Format(
            "Applied {} of '{}' to its prefab; {} other {} follow it where they did not change it.", *Path,
            Entity->GetName(), Others, OthersNoun);
        return FCommandResult(Message, Entity->GetNumber());
    }
    const FString Message = FString::Format(
        "Applied '{}' to its prefab ({} {} written); {} other {} follow it where they did not change a value.",
        Root.GetName(), *Written, *Written == 1 ? "object" : "objects", Others, OthersNoun);
    return FCommandResult(Message, Root.GetNumber());
}

FTransactionStep MPrefabCommandRunner::MakeFileStep(FEntityId Applied, TArray<FFileEdit> Edits) const
{
    // The applied instance keeps its values either way: they are the prefab's or its own again
    const auto Write = [Context = Context, World = &GetWorld(), Applied, Edits = MoveTemp(Edits)](
                           bool bBack) -> TResult<void>
    {
        // Checked before anything follows, so a change that another program made stays
        ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::Check(Edits, bBack));
        const auto WriteFiles = [&Edits, bBack]() -> TResult<int32>
        {
            ENGINE_RETURN_IF_ERROR(LFileEditsLibrary::Write(Edits, bBack));
            return Edits.Num();
        };
        const TArray<MWorld*> Worlds = GetFollowingWorlds(Context, *World);
        int32 Followers = 0;
        ENGINE_RETURN_IF_ERROR(LPrefabOverridesLibrary::FollowPrefabs(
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

TResult<void> MPrefabCommandRunner::ApplyProperty(FEntity Entity, FAssetId Prefab, FStringView Path) const
{
    const CPrefabLinkComponent& Link = Entity.GetComponent<CPrefabLinkComponent>();
    const FEntity Target = Context.Prefabs->FindPath(Prefab, Link.Path);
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
    const TResult<FPropertyTarget> Own = LEntityPropertiesLibrary::Find(*Context.Types, Entity, Path);
    ENGINE_RETURN_IF_ERROR(Own);
    if (!Target.IsValid())
    {
        return MakeError("The prefab has no {}.", Path);
    }
    const TResult<FPropertyTarget> Into = LEntityPropertiesLibrary::Find(*Context.Types, Target, Path);
    if (Into.IsError())
    {
        return MakeError("The prefab has no {}.", Path);
    }
    LReflectionLibrary::Copy(*Own->Property, Into->Object, Own->Object);
    Context.Types->RemapReferences(Target, LPrefabOverridesLibrary::GetPrefabIds(*Context.Prefabs, Prefab, Link.Root));
    Target.MarkChanged();
    return {};
}

void MPrefabCommandRunner::ApplyInstance(FEntity Root, FAssetId Prefab) const
{
    // References between the instance's entities follow into the prefab's ids
    const TMap<FEntityId, FEntityId> PrefabIds =
        LPrefabOverridesLibrary::GetPrefabIds(*Context.Prefabs, Prefab, Root.GetId());
    for (const FEntity Member : SPrefabLibrarySubsystem::GetInstanceEntities(Root))
    {
        const FEntity Target = Context.Prefabs->FindPath(Prefab, Member.GetComponent<CPrefabLinkComponent>().Path);
        if (!Target.IsValid())
        {
            continue;
        }
        LPrefabOverridesLibrary::CopyComponents(*Context.Types, Member, Target, Member == Root, true);
        Context.Types->RemapReferences(Target, PrefabIds);
        if (Member != Root)
        {
            Target.SetName(Member.GetName());
            Target.SetActive(Member.IsActiveSelf());
        }
    }
}

TResult<FCommandResult> MPrefabCommandRunner::Revert(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const CPrefabLinkComponent* const Link = Entity->FindComponent<CPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }
    ENGINE_RETURN_IF_ERROR(CheckWhole(*Entity));
    MPrefabValues Values(*Context.Prefabs, *Context.Types);
    const FEntity Base = Values.Find(*Link);
    if (!Base.IsValid())
    {
        return MakeError("The prefab of '{}' cannot be found.", Entity->GetName());
    }
    GetTransactions().Modify(*Entity);
    if (const FString* const Path = Arguments.FindArgument("path"))
    {
        return RevertProperty(*Entity, Base, *Path);
    }

    // Every component but a root's place, and an inner entity's name and switch
    const bool bRoot = Link->Path.IsEmpty();
    LPrefabOverridesLibrary::CopyComponents(*Context.Types, Base, *Entity, bRoot, false);
    if (!bRoot)
    {
        Entity->SetName(Base.GetName());
        Entity->SetActive(Base.IsActiveSelf());
    }
    GetWorld().RefreshTransforms();
    return FCommandResult(
        FString::Format("Reverted '{}' to its prefab's values.", Entity->GetName()), Entity->GetNumber());
}

TResult<FCommandResult> MPrefabCommandRunner::RevertProperty(FEntity Entity, FEntity Base, FStringView Path) const
{
    const FCommandResult Reverted(
        FString::Format("Reverted {} of '{}' to the prefab's value.", Path, Entity.GetName()), Entity.GetNumber());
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
    const TResult<FPropertyTarget> Own = LEntityPropertiesLibrary::Find(*Context.Types, Entity, Path);
    ENGINE_RETURN_IF_ERROR(Own);
    const TResult<FPropertyTarget> Prefab = LEntityPropertiesLibrary::Find(*Context.Types, Base, Path);
    if (Prefab.IsError())
    {
        return MakeError("The prefab has no {}.", Path);
    }
    LReflectionLibrary::Copy(*Own->Property, Own->Object, Prefab->Object);
    Entity.MarkChanged();
    GetWorld().RefreshTransforms();
    return Reverted;
}

TResult<FCommandResult> MPrefabCommandRunner::Unpack(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = GetEntity(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const FEntity Root = SPrefabLibrarySubsystem::FindInstanceRoot(*Entity);
    if (!Root.IsValid())
    {
        return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
    }

    ENGINE_RETURN_IF_ERROR(CheckWhole(Root));

    // One level: nested instances stay instances, the rest become plain entities
    const FAssetId Prefab = Root.GetComponent<CPrefabLinkComponent>().Prefab;
    const TArray<FEntity> Members = SPrefabLibrarySubsystem::GetInstanceEntities(Root);
    TMap<FEntityId, FEntityId> NewIds;
    int32 Plain = 0;
    for (const FEntity Member : Members)
    {
        const FEntity Inner = Context.Prefabs->FindPath(Prefab, Member.GetComponent<CPrefabLinkComponent>().Path);
        const CPrefabLinkComponent* const InnerLink = Inner.IsValid() ? Inner.FindComponent<CPrefabLinkComponent>() : nullptr;
        GetTransactions().Modify(Member);
        if (InnerLink == nullptr)
        {
            Member.RemoveComponent<CPrefabLinkComponent>();
            ++Plain;
            continue;
        }
        const FString NestedRoot = Context.Prefabs->GetPathOf(Prefab, Inner.GetWorld()->FindById(InnerLink->Root));
        CPrefabLinkComponent NestedLink = *InnerLink;
        NestedLink.Root = SPrefabLibrarySubsystem::GetInstanceId(Root.GetId(), NestedRoot);
        Member.EditComponent<CPrefabLinkComponent>() = NestedLink;
        if (const FEntityId Id = SPrefabLibrarySubsystem::GetInstanceId(NestedLink.Root, NestedLink.Path); Id != Member.GetId())
        {
            NewIds.Add(Member.GetId(), Id);
        }
    }

    // The entities of an instance have the ids that its own root gives them each time the scene opens
    for (const FEntity Member : Members)
    {
        if (const FEntityId* const Id = NewIds.Find(Member.GetId()))
        {
            Member.SetId(*Id);
        }
    }
    MoveReferences(NewIds);

    // The changes to entities that the prefab does not have are named by their paths in it
    if (Root.HasComponent<CUnreadObjectComponent>())
    {
        Root.EditComponent<CUnreadObjectComponent>().Object.Clear();
    }
    const int32 Nested = Members.Num() - Plain;
    const FStringView PlainNoun = Plain == 1 ? "entity" : "entities";
    if (Nested == 0)
    {
        const FString Message = FString::Format(
            "Unpacked '{}': its {} {} no longer follow the prefab.", Root.GetName(), Plain, PlainNoun);
        return FCommandResult(Message, Root.GetNumber());
    }
    const FString Message = FString::Format(
        "Unpacked '{}': {} {} no longer follow the prefab; {} stay part of the instances it held.", Root.GetName(),
        Plain, PlainNoun, Nested);
    return FCommandResult(Message, Root.GetNumber());
}
