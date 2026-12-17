#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "Transactions/MTransactions.h"

// The world's commands, which share the registry and what the tool gives. Every registered command holds the same
// runner, which keeps the clipboard when the tool has none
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

private: // Functions
    /** Registers edit.copy and edit.paste */
    static void RegisterClipboardCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return MTransactions::FromCommands(Commands).GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return MTransactions::FromCommands(Commands); }

    /** The entity that --Input names, or the selection without it */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments, FStringView Input = "entity") const
    {
        return FWorldCommands::GetEntity(GetWorld(), Arguments, Context.GetSelection, Input);
    }

    /** The entity that --entity names, the entities that --entities names, or every selected entity without either */
    [[nodiscard]] TResult<TArray<MEntity>> GetEntities(const MCommandArguments& Arguments) const;

    /** A new entity with a unique name close to Name, a new id and a transform, under Parent, recorded as made */
    [[nodiscard]] MEntity MakeEntity(FStringView Name, const FTransform& Local, MEntity Parent) const;

    /** entity.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments);

    /** entity.rename */
    [[nodiscard]] TResult<FCommandResult> Rename(const MCommandArguments& Arguments);

    /** entity.delete */
    [[nodiscard]] TResult<FCommandResult> Delete(const MCommandArguments& Arguments);

    /** entity.duplicate */
    [[nodiscard]] TResult<FCommandResult> Duplicate(const MCommandArguments& Arguments);

    /** A copy of Source beside it, recorded as made in the open transaction */
    [[nodiscard]] TResult<MEntity> DuplicateOne(MEntity Source) const;

    /** Selects the entities that a command made together, the last one primary */
    void SelectMade(TArrayView<const MEntity> Made) const;

    /** entity.list */
    [[nodiscard]] TResult<FCommandResult> List(const MCommandArguments& Arguments);

    /** One line of entity.list: Entity's name and number, id, components, then where it is */
    [[nodiscard]] FString DescribeEntity(MEntity Entity) const;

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

    /** edit.paste */
    [[nodiscard]] TResult<FCommandResult> Paste(const MCommandArguments& Arguments);

    /** Moves the pasted Roots of Made sideways together until none stands in the place of another entity */
    void StepAside(TArrayView<const MEntity> Made, TArrayView<const MEntity> Roots) const;

    /** mesh.addparts */
    [[nodiscard]] TResult<FCommandResult> AddParts(const MCommandArguments& Arguments);

    /** Gives Owner one child entity per part of Data that has none yet, each drawing its part of Template's mesh;
     *  the number made */
    int32 AddPartEntities(
        MEntity Owner, const struct FStaticMeshComponent& Template, const struct FMeshData& Data) const;

    /** component.add, or component.remove when bAdd is false */
    [[nodiscard]] TResult<FCommandResult> AddOrRemove(const MCommandArguments& Arguments, bool bAdd);

    /** Why the component called Name, found as Part of Type, cannot be added to or removed from Entity, if it cannot */
    [[nodiscard]] TResult<void> CheckComponentChange(MEntity Entity, FStringView Name,
        const TOptional<FComponentPart>& Part, const FComponentType* Type, bool bAdd) const;

    /** property.set */
    [[nodiscard]] TResult<FCommandResult> SetProperty(const MCommandArguments& Arguments);

    /** property.reset */
    [[nodiscard]] TResult<FCommandResult> ResetProperty(const MCommandArguments& Arguments);

    /** The property that Path names on Entity, when it can be edited */
    [[nodiscard]] TResult<FPropertyTarget> FindEditable(MEntity Entity, FStringView Path) const;

    /** The text to read into Property: Text, with an entity's name or number made its quoted id for a reference */
    [[nodiscard]] TResult<FString> GetValueText(const FPropertyInfo& Property, const FString& Text) const;

private: // Variables
    /** The mark between two parts of a line of entity.list */
    static constexpr FStringView PartSeparator = " \xC2\xB7 ";

    /** The first line of copied entities on the clipboard */
    static constexpr FStringView ClipboardHeader = "# Moon entities";

    /** How far a paste steps aside from what stands in its place, in centimeters: four steps of the editor's grid */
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
