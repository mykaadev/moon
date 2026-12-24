#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "Transactions/MTransactions.h"

// The world commands, sharing one runner that keeps the clipboard when the tool has none
class MWorldCommandRunner final
{
public: // Functions
    /** Constructor */
    MWorldCommandRunner(MCommands& InCommands, const FAuthoringCommandContext& InContext)
        : Commands(InCommands),
          Context(InContext)
    {
    }

    /** Registers the commands that make, name, copy, move and remove entities */
    static void RegisterEntityCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that change components and their properties */
    static void RegisterComponentCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that group and ungroup entities */
    static void RegisterGroupCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that copy, paste, reset and order whole components */
    static void RegisterValueCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Puts an entity under Parent, or under none, without moving it in the world */
    static void MoveUnder(MEntity Entity, MEntity Parent);

private: // Functions
    /** Registers edit.copy and edit.paste */
    static void RegisterClipboardCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return MTransactions::FromCommands(Commands).GetWorld(); }

    /** The world that shows: the game's while it plays, else the edited one */
    [[nodiscard]] MWorld& GetShownWorld() const { return Context.GetShownWorld ? Context.GetShownWorld() : GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return MTransactions::FromCommands(Commands); }

    /** The entity that --Input names, or the selection without it */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments, FStringView Input = "entity") const
    {
        return FWorldCommands::GetEntity(GetWorld(), Arguments, Context.GetSelection, Input);
    }

    /** The entity of the world that shows that --entity names, or the selection without it */
    [[nodiscard]] TResult<MEntity> GetShownEntity(const MCommandArguments& Arguments) const
    {
        return FWorldCommands::GetEntity(GetShownWorld(), Arguments, Context.GetSelection);
    }

    /** The entities that --entity or --entities names, else the selected ones */
    [[nodiscard]] TResult<TArray<MEntity>> GetEntities(const MCommandArguments& Arguments) const;

    /** A new entity with a unique name close to Name, recorded as made */
    [[nodiscard]] MEntity MakeEntity(FStringView Name, const FTransform& Local, MEntity Parent) const;

    /** entity.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments);

    /** entity.rename */
    [[nodiscard]] TResult<FCommandResult> Rename(const MCommandArguments& Arguments);

    /** entity.delete */
    [[nodiscard]] TResult<FCommandResult> Delete(const MCommandArguments& Arguments);

    /** entity.duplicate */
    [[nodiscard]] TResult<FCommandResult> Duplicate(const MCommandArguments& Arguments);

    /** A copy of Source and the entities under it, beside it, named by Names and recorded as made in the open transaction */
    [[nodiscard]] TResult<MEntity> DuplicateOne(MEntity Source, class MFreeNames& Names) const;

    /** Selects the entities that a command made together, the last one primary */
    void SelectMade(TArrayView<const MEntity> Made) const;

    /** entity.list */
    [[nodiscard]] TResult<FCommandResult> List(const MCommandArguments& Arguments);

    /** The row of entity.list for Entity */
    [[nodiscard]] TArray<FString> DescribeEntity(MEntity Entity) const;

    /** entity.show */
    [[nodiscard]] TResult<FCommandResult> Show(const MCommandArguments& Arguments);

    /** entity.references */
    [[nodiscard]] TResult<FCommandResult> References(const MCommandArguments& Arguments);

    /** entity.move */
    [[nodiscard]] TResult<FCommandResult> MoveToFolder(const MCommandArguments& Arguments);

    /** entity.setActive */
    [[nodiscard]] TResult<FCommandResult> SetActive(const MCommandArguments& Arguments);

    /** folder.rename */
    [[nodiscard]] TResult<FCommandResult> RenameFolder(const MCommandArguments& Arguments);

    /** edit.copy */
    [[nodiscard]] TResult<FCommandResult> Copy(const MCommandArguments& Arguments);

    /** The entities of Entities that are copied one by one; an instance whose root is among them is its root alone */
    [[nodiscard]] static TArray<MEntity> GetObjects(TArrayView<const MEntity> Entities);

    /** edit.cut */
    [[nodiscard]] TResult<FCommandResult> Cut(const MCommandArguments& Arguments);

    /** entity.group */
    [[nodiscard]] TResult<FCommandResult> Group(const MCommandArguments& Arguments);

    /** entity.ungroup */
    [[nodiscard]] TResult<FCommandResult> Ungroup(const MCommandArguments& Arguments);

    /** The entities of a list that are under no other of it, so each is changed once */
    [[nodiscard]] static TArray<MEntity> GetRoots(TArrayView<const MEntity> Entities);

    /** Why an entity cannot go under another parent */
    [[nodiscard]] static TResult<void> CheckCanMove(MEntity Entity);

    /** component.copy */
    [[nodiscard]] TResult<FCommandResult> CopyValues(const MCommandArguments& Arguments);

    /** component.paste */
    [[nodiscard]] TResult<FCommandResult> PasteValues(const MCommandArguments& Arguments);

    /** component.reset */
    [[nodiscard]] TResult<FCommandResult> ResetValues(const MCommandArguments& Arguments);

    /** component.move */
    [[nodiscard]] TResult<FCommandResult> MoveBehavior(const MCommandArguments& Arguments);

    /** The component that --component names on Entity */
    [[nodiscard]] TResult<FComponentPart> GetPart(MEntity Entity, const MCommandArguments& Arguments) const;

    /** Tells the world that values of Entity changed, then gives the result with Message */
    [[nodiscard]] FCommandResult FinishValues(MEntity Entity, FStringView Message) const;

    /** edit.paste */
    [[nodiscard]] TResult<FCommandResult> Paste(const MCommandArguments& Arguments);

    /** Fails when one of Objects, the texts of copied entities, is an instance that would put the open document in itself */
    [[nodiscard]] TResult<void> CheckCanHold(TArrayView<const FString> Objects) const;

    /** Moves the pasted Roots of Made sideways until none stands in another's place */
    void StepAside(TArrayView<const MEntity> Made, TArrayView<const MEntity> Roots) const;

    /** mesh.addparts */
    [[nodiscard]] TResult<FCommandResult> AddParts(const MCommandArguments& Arguments);

    /** Gives Owner a child entity per part of Data that has none, returning how many it made */
    int32 AddPartEntities(
        MEntity Owner, const struct FStaticMeshComponent& Template, const struct FMeshData& Data) const;

    /** component.add, or component.remove when bAdd is false */
    [[nodiscard]] TResult<FCommandResult> AddOrRemove(const MCommandArguments& Arguments, bool bAdd);

    /** Why the component called Name cannot be added to or removed from Entity */
    [[nodiscard]] TResult<void> CheckComponentChange(MEntity Entity, FStringView Name,
        const TOptional<FComponentPart>& Part, const FComponentType* Type, bool bAdd) const;

    /** True when the prefab of Entity gives it the part with Key, or false without a prefab */
    [[nodiscard]] bool IsFromPrefab(MEntity Entity, FStringView Key) const;

    /** property.get */
    [[nodiscard]] TResult<FCommandResult> GetProperty(const MCommandArguments& Arguments);

    /** The values of the properties of Struct in Object */
    [[nodiscard]] static FCommandTable ListProperties(const FStructInfo& Struct, const void* Object);

    /** The value of Property in Object as saved files write it; of a struct only what differs from its defaults */
    [[nodiscard]] static FString WriteProperty(const FPropertyInfo& Property, const void* Value);

    /** property.set */
    [[nodiscard]] TResult<FCommandResult> SetProperty(const MCommandArguments& Arguments);

    /** property.reset */
    [[nodiscard]] TResult<FCommandResult> ResetProperty(const MCommandArguments& Arguments);

    /** Sets a value of the game that plays, for play.set */
    [[nodiscard]] TResult<FCommandResult> SetPlayedProperty(const MCommandArguments& Arguments);

    /** Reads --value into --path of Entity, or leaves it as it was and tells why */
    [[nodiscard]] TResult<FCommandResult> WriteValue(MEntity Entity, const MCommandArguments& Arguments) const;

    /** The property that Path names on Entity, when it can be edited */
    [[nodiscard]] TResult<FPropertyTarget> FindEditable(MEntity Entity, FStringView Path) const;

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
    MCommands& Commands;

    /** What the tool gives */
    FAuthoringCommandContext Context;

    /** The clipboard when the context has none */
    FString Clipboard;
};
