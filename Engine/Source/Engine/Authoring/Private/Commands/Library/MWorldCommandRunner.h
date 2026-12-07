#pragma once

#include "Commands/CommandsTypes.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"

// The world's commands, which share the registry and what the tool gives. Every registered command holds the same
// runner, which keeps the clipboard when the tool has none
class MWorldCommandRunner final
{
public: // Functions
    explicit MWorldCommandRunner(MCommands& InCommands, const FWorldCommandContext& InContext)
        : Commands(InCommands),
          Context(InContext)
    {
    }

    /** Registers the commands that make, name, move and remove entities */
    static void RegisterEntityCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers edit.copy and edit.paste */
    static void RegisterClipboardCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

    /** Registers the commands that change components and their properties */
    static void RegisterComponentCommands(MCommands& Commands, const TSharedPtr<MWorldCommandRunner>& Runner);

private: // Functions
    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return Commands.GetTransactions().GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return Commands.GetTransactions(); }

    /** The entity that --Input names, or the selection without it */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments, FStringView Input = "entity") const;

    /** The entity that --Input names, or none without it */
    [[nodiscard]] TResult<MEntity> GetOptionalEntity(const MCommandArguments& Arguments, FStringView Input) const;

    /** The entities that --entities names, or every selected entity without it */
    [[nodiscard]] TResult<TArray<MEntity>> GetEntities(const MCommandArguments& Arguments) const;

    /** Tells the tool about Entity */
    void Select(MEntity Entity) const;

    /** A new entity with a unique name close to Name, a new id and a transform, under Parent, recorded as made */
    [[nodiscard]] MEntity MakeEntity(FStringView Name, const FTransform& Local, MEntity Parent) const;

    /** Records Made, or every entity of its instance when it is one, as made; the number of entities recorded */
    int32 RecordCreated(MEntity Made) const;

    /** entity.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments) const;

    /** entity.rename */
    [[nodiscard]] TResult<FCommandResult> Rename(const MCommandArguments& Arguments) const;

    /** entity.delete */
    [[nodiscard]] TResult<FCommandResult> Delete(const MCommandArguments& Arguments) const;

    /** entity.duplicate */
    [[nodiscard]] TResult<FCommandResult> Duplicate(const MCommandArguments& Arguments) const;

    /** A copy of Source beside it, recorded as made in the open transaction */
    [[nodiscard]] TResult<MEntity> DuplicateOne(MEntity Source) const;

    /** entity.list */
    [[nodiscard]] TResult<FCommandResult> List(const MCommandArguments& Arguments) const;

    /** One line of entity.list: Entity's name and number, id, components, then where it is */
    [[nodiscard]] FString DescribeEntity(MEntity Entity) const;

    /** entity.show */
    [[nodiscard]] TResult<FCommandResult> Show(const MCommandArguments& Arguments) const;

    /** entity.references */
    [[nodiscard]] TResult<FCommandResult> References(const MCommandArguments& Arguments) const;

    /** entity.move */
    [[nodiscard]] TResult<FCommandResult> MoveToFolder(const MCommandArguments& Arguments) const;

    /** entity.setActive */
    [[nodiscard]] TResult<FCommandResult> SetActive(const MCommandArguments& Arguments) const;

    /** folder.rename */
    [[nodiscard]] TResult<FCommandResult> RenameFolder(const MCommandArguments& Arguments) const;

    /** edit.copy */
    [[nodiscard]] TResult<FCommandResult> Copy(const MCommandArguments& Arguments) const;

    /** edit.paste */
    [[nodiscard]] TResult<FCommandResult> Paste(const MCommandArguments& Arguments) const;

    /** Adds Entity, then the entities under it, to List, each once */
    void AddWithChildren(MEntity Entity, TArray<MEntity>& List) const;

    /** mesh.addparts */
    [[nodiscard]] TResult<FCommandResult> AddParts(const MCommandArguments& Arguments) const;

    /** Gives Owner one child entity per part of Data that has none yet, each drawing its part of Template's mesh;
     *  the number made */
    int32 AddPartEntities(
        MEntity Owner, const struct FStaticMeshComponent& Template, const struct FMeshData& Data) const;

    /** component.add */
    [[nodiscard]] TResult<FCommandResult> AddComponent(const MCommandArguments& Arguments) const
    {
        return AddOrRemove(Arguments, true);
    }

    /** component.remove */
    [[nodiscard]] TResult<FCommandResult> RemoveComponent(const MCommandArguments& Arguments) const
    {
        return AddOrRemove(Arguments, false);
    }

    /** component.add, or component.remove when bAdd is false */
    [[nodiscard]] TResult<FCommandResult> AddOrRemove(const MCommandArguments& Arguments, bool bAdd) const;

    /** Why the component called Name, found as Part of Type, cannot be added to or removed from Entity, if it cannot */
    [[nodiscard]] TResult<void> CheckComponentChange(MEntity Entity, FStringView Name,
        const TOptional<FComponentPart>& Part, const FComponentType* Type, bool bAdd) const;

    /** property.set */
    [[nodiscard]] TResult<FCommandResult> SetProperty(const MCommandArguments& Arguments) const;

    /** property.reset */
    [[nodiscard]] TResult<FCommandResult> ResetProperty(const MCommandArguments& Arguments) const;

    /** The property that Path names on Entity, when it can be edited */
    [[nodiscard]] TResult<FPropertyTarget> FindEditable(MEntity Entity, FStringView Path) const;

    /** The text to read into Property: Text, with an entity's name or number made its quoted id for a reference */
    [[nodiscard]] TResult<FString> GetValueText(const FPropertyInfo& Property, const FString& Text) const;

    /** The error for a value of Property, at Path, that is not a number or is outside its limits */
    [[nodiscard]] static FError GetLimitError(const FPropertyInfo& Property, FStringView Path);

    /** The --entity input that most commands take */
    [[nodiscard]] static FCommandInput GetEntityInput();

private: // Variables
    /** The first line of copied entities on the clipboard, and the line between two objects */
    static constexpr FStringView ClipboardHeader = "# Moon entities";
    static constexpr FStringView ObjectSeparator = "\n# ---\n";

    /** The registry, which holds the transactions */
    MCommands& Commands;

    /** What the tool gives */
    FWorldCommandContext Context;

    /** The clipboard when the context has none */
    mutable FString Clipboard;
};
