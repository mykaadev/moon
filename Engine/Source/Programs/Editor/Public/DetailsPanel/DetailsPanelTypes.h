#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// One property that a Details edit changed
struct FDetailsChange final
{
    /** The component and the property, such as "Sprite.Size" */
    FString Path{};

    /** True when it went back to its default */
    bool bReset = false;

    /** True when the value it went back to is the prefab's */
    bool bFromPrefab = false;
};

// A change being made in Details: one transaction, open while a field is held
struct FDetailsEdit final
{
    /** The entity */
    MEntity Entity{};

    /** How commands named the entity when the edit began */
    FString Reference{};

    /** The other selected entities, which take the same changes */
    TArray<MEntity> Others{};

    /** True when the name changed */
    bool bRenamed = false;

    /** The properties that changed */
    TArray<FDetailsChange> Changes{};
};

// What Details shows
enum class EDetailsPage : uint8
{
    Nothing, // Nothing is selected
    Folder,  // An Outliner folder
    One,     // One entity
    Many,    // Several entities
    Asset,   // The Asset Viewer is in front, with its own facts
};

// The top of Details for one entity: its name, Active, id and place, and its prefab
struct FDetailsHeaderView final
{
    /** The icon of the entity's kind */
    EUIIcon Icon = EUIIcon::Entity;

    /** The entity's name */
    FString Name{};

    /** True while the entity itself is switched on */
    bool bActive = true;

    /** What the Active switch does */
    FString ActiveTooltip{};

    /** The entity's id, or why it has none */
    FString IdText{};

    /** True when the entity has an id */
    bool bHasId = false;

    /** Its parent, its world and its folder */
    FString Place{};

    /** True for an entity of a prefab instance */
    bool bPrefab = false;

    /** PREFAB or SCENE */
    FString PrefabTag{};

    /** The prefab's folder in Content */
    FString PrefabLabel{};

    /** True when the prefab's asset is gone */
    bool bPrefabMissing = false;

    /** The instance's root, when the entity is inside the instance */
    FString PartOf{};

    /** True when the prefab's buttons can be used */
    bool bCanUsePrefab = false;

    /** True when Apply shows; a scene changes where it is open */
    bool bCanApply = false;

    /** What Revert does */
    FString RevertTooltip{};

    /** What Unpack does */
    FString UnpackTooltip{};
};

// A component's block: its header, and what the property grid needs to draw and edit it
struct FDetailsComponentView final
{
    /** Its name on the entity, such as "Sprite" or "Spinner-2" */
    FString Key{};

    /** Its name for people */
    FString DisplayName{};

    /** True when a value differs from its default or its prefab's */
    bool bChanged = false;

    /** True while its properties are folded */
    bool bFolded = false;

    /** True when its header has a remove button */
    bool bRemovable = false;

    /** What the remove button says */
    FString RemoveTooltip{};

    /** Its reflected struct */
    const FStructInfo* Struct = nullptr;

    /** The component's memory */
    void* Component = nullptr;

    /** What the property grid needs to draw it */
    FPropertyGridContext Context{};

    /** Called before the grid writes a change */
    FPropertyEditFunction OnBeforeEdit{};

    /** True for a behavior's block, which has an on and off switch */
    bool bBehavior = false;

    /** For a behavior: whether it is switched on */
    bool bEnabled = false;

    /** For a behavior: what its switch does, shown when the mouse rests on it */
    FString EnabledTooltip{};
};

// The components of an entity, or of several, as Details lists them
struct FDetailsComponentsView final
{
    /** A block for each shown component */
    TArray<FDetailsComponentView> Components{};

    /** What Details says when a search or a filter hides every property, or empty */
    FString NoMatchText{};

    /** The components that reflection does not describe, by name; shown while no search or filter is on */
    TArray<FString> Others{};
};

// The top of Details for several entities
struct FDetailsManyView final
{
    /** How many entities are selected */
    FString Title{};

    /** The first names of the selected entities */
    FString Names{};

    /** The delete button's label */
    FString DeleteLabel{};
};

// A selected Outliner folder
struct FDetailsFolderView final
{
    /** The name being typed for the folder */
    FString Name{};

    /** How many entities the folder holds */
    FString CountLine{};

    /** True when the typed name can be given to the folder */
    bool bCanRename = false;
};

// The top of World Settings
struct FWorldSettingsView final
{
    /** The scene's name */
    FString Heading{};

    /** Where the scene is kept */
    FString Where{};

    /** True while the game plays */
    bool bPlaying = false;

    /** The settings entity, or an invalid one when the world has none */
    MEntity Settings{};
};

// Details' own menu actions
enum class EDetailsAction : uint8
{
    AddComponent,  // Value: the component's display name
    CopyValue,
    CopyPath,
    ShowSource,
};
