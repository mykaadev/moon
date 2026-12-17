#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "Transactions/MTransactions.h"

// The commands that change the entities of a world: they make, name, delete, duplicate and list entities, put them in
// Outliner folders, switch them on and off, add and remove components, set and reset properties, copy and paste, and
// make entities for a mesh's parts. Copy puts entities and their children on the clipboard as object text; paste makes
// them again with new ids. They change the world of the registry's transactions, so each one can be undone. An entity
// is named by its name, the first one with it, or by "#" and its number
//
// Of the context it reads Types, which must be set, Prefabs, Meshes, CanEdit, GetSelection, GetSelectedEntities,
// Select, SelectMany, GetNewLocation, GetClipboard and SetClipboard
//
//     FAuthoringCommandContext Context;
//     Context.Types = &Application.GetComponentTypes();
//     FWorldCommands::Register(Commands, Context);
//     Commands.RunLine("property.set --entity=Ship --path=Sprite.Tint --value=\"#FF8000FF\"", EChangeSource::Console);
class FWorldCommands final
{
public: // Functions
    FWorldCommands() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** The entity that Reference names in World: a name, or "#" and a number */
    [[nodiscard]] static TResult<MEntity> FindEntity(MWorld& World, FStringView Reference);

    /** The entity of World that Result is about, or an invalid handle when it is about none */
    [[nodiscard]] static MEntity GetResultEntity(MWorld& World, const FCommandResult& Result);

    /** How commands name Entity: its name when no entity before it has the same one, "#" and its number otherwise */
    [[nodiscard]] static FString GetReference(MEntity Entity);

    /** The property that Path names on Entity: a component, by its type name or its name for people, then property
     *  names, such as "Sprite.Tint" or "FTransformComponent.Local.Location" */
    [[nodiscard]] static TResult<FPropertyTarget> FindProperty(
        const class MComponentRegistry& Types, MEntity Entity, FStringView Path);

    /** Base when no entity of World has that name, otherwise Base followed by the first number that makes it free, such
     *  as "Rock 2" */
    [[nodiscard]] static FString MakeUniqueName(MWorld& World, FStringView Base);

    /** Base when IsTaken says it is free, otherwise Base, Separator and the first number that makes it free; a number
     *  Base ends in after Separator counts on, so "Rock 2" gives "Rock 3" */
    [[nodiscard]] static FString FindFreeName(
        FStringView Base, char Separator, const TFunction<bool(FStringView)>& IsTaken);

    /** Gives Entity a free name close to its own, which its own name does not count against */
    static void GiveFreeName(MEntity Entity);

    /** Why the value of Property in Value, at Path, cannot be kept: outside its limits, or not a number */
    [[nodiscard]] static TResult<void> CheckLimits(const FPropertyInfo& Property, const void* Value, FStringView Path);

    /** The entity that --Input names in World, or the one GetSelection gives without it */
    [[nodiscard]] static TResult<MEntity> GetEntity(MWorld& World, const MCommandArguments& Arguments,
        const TFunction<MEntity()>& GetSelection, FStringView Input = "entity");

    /** The entity that --Input names in World, or none without it */
    [[nodiscard]] static TResult<MEntity> GetOptionalEntity(
        MWorld& World, const MCommandArguments& Arguments, FStringView Input);

    /** The --location input, such as [100, 0, 0], or where GetNewLocation puts new things without it */
    [[nodiscard]] static TResult<FVector> ReadLocation(
        const MCommandArguments& Arguments, const TFunction<FVector()>& GetNewLocation);

    /** Records Made, or every entity of its instance when it is one, as made in Transactions; the number recorded */
    static int32 RecordCreated(MTransactions& Transactions, MEntity Made);

    /** Hands Entity to OnSelect, when the tool gave one */
    static void Select(const TFunction<void(MEntity)>& OnSelect, MEntity Entity);

    /** Adds Root, then every authored entity under it, to List, each once */
    static void AddHierarchy(MEntity Root, TArray<MEntity>& List);

    /** The --entity input that most commands take */
    [[nodiscard]] static FCommandInput GetEntityInput();

    /** The --entities input of the commands that take several */
    [[nodiscard]] static FCommandInput GetEntitiesInput();

private: // Functions
    /** Points Target, whose property is a list called Name, at the list's element number Element */
    [[nodiscard]] static TResult<void> EnterElement(FPropertyTarget& Target, FStringView Name, int32 Element);
};
