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

    /** True when the value it went back to is the prefab's */
    bool bFromPrefab = false;
};

// A change being made in Details: one transaction, open while a field is held
struct FDetailsEdit final
{
    /** The entity */
    FEntity Entity;

    /** How commands named the entity when the edit began */
    FString Reference;

    /** The other selected entities, which take the same changes */
    TArray<FEntity> Others{};

    /** True when the name changed */
    bool bRenamed = false;

    /** The properties that changed */
    TArray<FDetailsChange> Changes{};
};

// The Details panel (Scene.Details), as the Main board draws it: a banner while the game
// plays; the selected entity's name, its Active switch and its id; a search over property
// names, a Changed filter and Add; then each reflected component, foldable, with how many of
// its values differ from the defaults, its properties under their categories, and a button
// that removes it. A selected Outliner folder shows its name and what folders are instead.
// Beside it, World Settings (Scene.WorldSettings) edits the open scene's settings. Edits
// apply at once. In the edit world each edit is a transaction, from the press on a field to
// its release, with the commands that make the same change; the play world keeps no history
//
// Owner of:   the property search, the Changed filter, which components are folded
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, its scene, the property grid, the UI layer
// Saved:      nothing
class SDetailsPanel final
{
public: // Functions
    /** The details of InEditor */
    explicit SDetailsPanel(class MEditor& InEditor);

    /** Registers the panel and World Settings */
    void Start();

    /** Removes them */
    void Stop();

private:
    /** Draws the panel */
    void Draw();

    /** Draws World Settings: the open scene's settings */
    void DrawWorldSettings();

    /** Draws the selected folder: its name, which can be changed, and what it holds */
    void DrawFolder(FStringView Folder);

    /** Draws the name, the Active switch and the id of Entity */
    void DrawHeader(FEntity Entity);

    /** Draws Details for several selected entities: how many, the components they all have, and their values, which an edit sets on all of them */
    void DrawMany(TArrayView<const FEntity> Selected);

    /** Draws the search, the Changed filter, Add and the note on how fields map */
    void DrawToolBar(FEntity Entity);

    /** Draws each reflected component of Entity that the filters let through; true when a value changed */
    [[nodiscard]] bool DrawComponents(FEntity Entity, bool bRemovable);

    /** Draws Add and its menu of the registered components that Entity does not have */
    void DrawAddComponent(FEntity Entity);

    /** Draws how reflection's markers turn into fields */
    static void DrawFieldMap();

    /** Draws the right-click menu of the property ContextPath of ContextEntity */
    void DrawPropertyMenu();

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

    /** While several entities are edited together, the ones besides the primary, which an edit that begins takes in too */
    TArray<FEntity> EditOthers;

    /** The paths, such as "Sprite.Tint", whose "Multiple Values" was clicked, for the selection RevealedFor */
    TArray<FString> RevealedPaths;
    TArray<FEntity> RevealedFor;

    /** The property search */
    FString Search;

    /** Show only the values that differ from their defaults */
    bool bChangedOnly = false;

    /** The names of the folded components */
    TArray<FString> Folded;

    /** The right-clicked property: its entity and its path, such as "Sprite.Size", until its menu closes */
    FEntity ContextEntity;
    FString ContextPath;
    bool bOpenPropertyMenu = false;

    /** The folder name being typed, and the folder it was for */
    FString FolderName;
    FString FolderNameOf;
};
