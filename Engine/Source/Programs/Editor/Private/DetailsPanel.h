#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// One property that a Details edit changed
struct FDetailsChange final
{
    /** The component and the property, such as "Sprite.Size" */
    FString Path;

    /** True when it went back to its default */
    bool bReset = false;
};

// A change being made in Details: one transaction, open while a field is held
struct FDetailsEdit final
{
    /** The entity */
    FEntity Entity;

    /** How commands named the entity when the edit began */
    FString Reference;

    /** True when the name changed */
    bool bRenamed = false;

    /** The properties that changed */
    TArray<FDetailsChange> Changes{};
};

// The Details panel (Level.Details): the selected entity's name, then each of its reflected
// components with its properties, the names of the others, and buttons to add or remove a
// component or delete the entity. Edits apply at once. In the edit world each edit is a
// transaction, from the press on a field to its release, with the commands that make the same
// change; the play world keeps no history
//
// Owner of:   nothing
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the UI layer
// Saved:      nothing
class SDetailsPanel final
{
public: // Functions
    /** The details of InEditor */
    explicit SDetailsPanel(class MEditor& InEditor);

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

    /** Draws Add Component and its menu of the registered components that Entity does not have */
    void DrawAddComponent(FEntity Entity);

    /** Opens a transaction titled Title for a change to Entity, unless one is open or the game plays */
    void BeginEdit(FEntity Entity, FStringView Title);

    /** Adds the commands of the open edit to its transaction, with the values they ended with, and ends it */
    void EndEdit();

    /** Adds or removes a component: with a command in the edit world, at once in the play world */
    void AddOrRemove(FEntity Entity, const struct FComponentType& Type, bool bAdd);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The edit being made, while a field is held */
    TOptional<FDetailsEdit> Edit;
};
