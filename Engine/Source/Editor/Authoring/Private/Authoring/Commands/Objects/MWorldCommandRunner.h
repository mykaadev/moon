#pragma once

#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "World/Registries/MComponentRegistry.h"

// The world commands, sharing one runner that keeps the clipboard when the tool has none
class MWorldCommandRunner final
{
public: // Functions
    /** Constructor */
    MWorldCommandRunner(MCommandRegistry& InCommands, const FAuthoringCommandContext& InContext)
        : Commands(InCommands),
          Context(InContext)
    {
    }

    /** Registers the commands that make, name, copy, move and remove entities */
    static void RegisterEntityCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that change components and their properties */
    static void RegisterComponentCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that group and ungroup entities */
    static void RegisterGroupCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that copy, paste, reset and order whole components */
    static void RegisterValueCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Puts an entity under Parent, or under none, without moving it in the world */
    static void MoveUnder(FEntity Entity, FEntity Parent);

private: // Functions
    /** Registers edit.copy and edit.paste */
    static void RegisterClipboardCommands(MCommandRegistry& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return MTransactions::FromCommands(Commands).GetWorld(); }

    /** The world that shows: the game's while it plays, else the edited one */
    [[nodiscard]] MWorld& GetShownWorld() const { return Context.GetShownWorld ? Context.GetShownWorld() : GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return MTransactions::FromCommands(Commands); }

    /** The entity that --Input names, or the selection without it */
    [[nodiscard]] TResult<FEntity> GetEntity(const FCommandArguments& Arguments, FStringView Input = "entity") const
    {
        return LWorldCommandsLibrary::GetEntity(GetWorld(), Arguments, Context.GetSelection, Input);
    }

    /** The entity of the world that shows that --entity names, or the selection without it */
    [[nodiscard]] TResult<FEntity> GetShownEntity(const FCommandArguments& Arguments) const
    {
        return LWorldCommandsLibrary::GetEntity(GetShownWorld(), Arguments, Context.GetSelection);
    }

    /** The entities that --entity or --entities names, else the selected ones */
    [[nodiscard]] TResult<TArray<FEntity>> GetEntities(const FCommandArguments& Arguments) const;

    /** A new entity with a unique name close to Name, recorded as made */
    [[nodiscard]] FEntity MakeEntity(FStringView Name, const FTransform& Local, FEntity Parent) const;

    /** entity.create */
    [[nodiscard]] TResult<FCommandResult> Create(const FCommandArguments& Arguments);

    /** entity.rename */
    [[nodiscard]] TResult<FCommandResult> Rename(const FCommandArguments& Arguments);

    /** entity.delete */
    [[nodiscard]] TResult<FCommandResult> Delete(const FCommandArguments& Arguments);

    /** entity.duplicate */
    [[nodiscard]] TResult<FCommandResult> Duplicate(const FCommandArguments& Arguments);

    /** A copy of Source and the entities under it, beside it, named by Names and recorded as made in the open transaction */
    [[nodiscard]] TResult<FEntity> DuplicateOne(FEntity Source, class MFreeNames& Names) const;

    /** Selects the entities that a command made together, the last one primary */
    void SelectMade(TArrayView<const FEntity> Made) const;

    /** entity.list */
    [[nodiscard]] TResult<FCommandResult> List(const FCommandArguments& Arguments);

    /** The row of entity.list for Entity */
    [[nodiscard]] TArray<FString> DescribeEntity(FEntity Entity) const;

    /** entity.show */
    [[nodiscard]] TResult<FCommandResult> Show(const FCommandArguments& Arguments);

    /** entity.references */
    [[nodiscard]] TResult<FCommandResult> References(const FCommandArguments& Arguments);

    /** entity.move */
    [[nodiscard]] TResult<FCommandResult> MoveToFolder(const FCommandArguments& Arguments);

    /** entity.setActive */
    [[nodiscard]] TResult<FCommandResult> SetActive(const FCommandArguments& Arguments);

    /** folder.rename */
    [[nodiscard]] TResult<FCommandResult> RenameFolder(const FCommandArguments& Arguments);

    /** edit.copy */
    [[nodiscard]] TResult<FCommandResult> Copy(const FCommandArguments& Arguments);

    /** The entities of Entities that are copied one by one; an instance whose root is among them is its root alone */
    [[nodiscard]] static TArray<FEntity> GetObjects(TArrayView<const FEntity> Entities);

    /** edit.cut */
    [[nodiscard]] TResult<FCommandResult> Cut(const FCommandArguments& Arguments);

    /** entity.group */
    [[nodiscard]] TResult<FCommandResult> Group(const FCommandArguments& Arguments);

    /** entity.ungroup */
    [[nodiscard]] TResult<FCommandResult> Ungroup(const FCommandArguments& Arguments);

    /** The entities of a list that are under no other of it, so each is changed once */
    [[nodiscard]] static TArray<FEntity> GetRoots(TArrayView<const FEntity> Entities);

    /** Why an entity cannot go under another parent */
    [[nodiscard]] static TResult<void> CheckCanMove(FEntity Entity);

    /** component.copy */
    [[nodiscard]] TResult<FCommandResult> CopyValues(const FCommandArguments& Arguments);

    /** component.paste */
    [[nodiscard]] TResult<FCommandResult> PasteValues(const FCommandArguments& Arguments);

    /** component.reset */
    [[nodiscard]] TResult<FCommandResult> ResetValues(const FCommandArguments& Arguments);

    /** component.move */
    [[nodiscard]] TResult<FCommandResult> MoveBehavior(const FCommandArguments& Arguments);

    /** The component that --component names on Entity */
    [[nodiscard]] TResult<FComponentPart> GetPart(FEntity Entity, const FCommandArguments& Arguments) const;

    /** Tells the world that values of Entity changed, then gives the result with Message */
    [[nodiscard]] FCommandResult FinishValues(FEntity Entity, FStringView Message) const;

    /** edit.paste */
    [[nodiscard]] TResult<FCommandResult> Paste(const FCommandArguments& Arguments);

    /** Fails when one of Objects, the texts of copied entities, is an instance that would put the open document in itself */
    [[nodiscard]] TResult<void> CheckCanHold(TArrayView<const FString> Objects) const;

    /** Moves the pasted Roots of Made sideways until none stands in another's place */
    void StepAside(TArrayView<const FEntity> Made, TArrayView<const FEntity> Roots) const;

    /** mesh.addparts */
    [[nodiscard]] TResult<FCommandResult> AddParts(const FCommandArguments& Arguments);

    /** Gives Owner a child entity per part of Data that has none, returning how many it made */
    int32 AddPartEntities(
        FEntity Owner, const struct CStaticMeshComponent& Template, const struct FMeshData& Data) const;

    /** component.add, or component.remove when bAdd is false */
    [[nodiscard]] TResult<FCommandResult> AddOrRemove(const FCommandArguments& Arguments, bool bAdd);

    /** Why the component called Name cannot be added to or removed from Entity */
    [[nodiscard]] TResult<void> CheckComponentChange(FEntity Entity, FStringView Name,
        const TOptional<FComponentPart>& Part, const FComponentType* Type, bool bAdd) const;

    /** True when the prefab of Entity gives it the part with Key, or false without a prefab */
    [[nodiscard]] bool IsFromPrefab(FEntity Entity, FStringView Key) const;

    /** property.get */
    [[nodiscard]] TResult<FCommandResult> GetProperty(const FCommandArguments& Arguments);

    /** property.set */
    [[nodiscard]] TResult<FCommandResult> SetProperty(const FCommandArguments& Arguments);

    /** property.reset */
    [[nodiscard]] TResult<FCommandResult> ResetProperty(const FCommandArguments& Arguments);

    /** Sets a value of the game that plays, for play.set */
    [[nodiscard]] TResult<FCommandResult> SetPlayedProperty(const FCommandArguments& Arguments);

    /** Reads --value into --path of Entity, or leaves it as it was and tells why */
    [[nodiscard]] TResult<FCommandResult> WriteValue(FEntity Entity, const FCommandArguments& Arguments) const;

    /** The property that Path names on Entity, when it can be edited */
    [[nodiscard]] TResult<FPropertyTarget> FindEditable(FEntity Entity, FStringView Path) const;

    /** The text to read into Property, with the name of an entity of World made a quoted id */
    [[nodiscard]] static TResult<FString> GetValueText(MWorld& World, const FPropertyInfo& Property, const FString& Text);

private: // Variables
    /** The first line of copied entities on the clipboard */
    static constexpr FStringView ClipboardHeader = "# Moon entities";

    /** How far a paste steps aside from what stands in its place, in centimeters */
    static constexpr float PasteStep = 64.0f;

    /** How close two entities are, in centimeters, to stand in the same place */
    static constexpr float SamePlace = 0.1f;

    /** The line between two copied objects on the clipboard */
    static constexpr FStringView ObjectSeparator = "\n# ---\n";

    /** The registry, which holds the transactions */
    MCommandRegistry& Commands;

    /** What the tool gives */
    FAuthoringCommandContext Context;

    /** The clipboard when the context has none */
    FString Clipboard;
};
