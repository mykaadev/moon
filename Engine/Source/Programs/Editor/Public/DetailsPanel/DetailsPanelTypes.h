#pragma once

#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"
#include "UI/UITypes.h"
#include "World/MEntity.h"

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

// A value that the current component's grid changes in this frame, on its way to the other selected entities
struct FDetailsChangedValue final
{
    /** The property's path from the component on, such as "Transform.Local.Location" */
    FString Path;

    /** The numbers it had before, for a value of several numbers, so only the ones that changed go on; empty when the whole value goes */
    TArray<float> Before;
};

// A change being made in Details: one transaction, open while a field is held
struct FDetailsEdit final
{
    /** The entity */
    MEntity Entity;

    /** How commands named the entity when the edit began */
    FString Reference;

    /** The other selected entities, which take the same changes */
    TArray<MEntity> Others;

    /** True when the name changed */
    bool bRenamed = false;

    /** The properties that changed */
    TArray<FDetailsChange> Changes;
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

// The top of Details for one entity: its name, Active, and its prefab
struct FDetailsHeaderView final
{
    /** The icon of the entity's type */
    EUIIcon Icon = EUIIcon::Box;

    /** The icon's color, the color of the entity's main component */
    FColor IconColor;

    /** The entity's name */
    FString Name;

    /** True while the entity itself is switched on */
    bool bActive = true;

    /** What the Active switch does */
    FString ActiveTooltip;

    /** True for an entity of a prefab instance */
    bool bPrefab = false;

    /** PREFAB or SCENE */
    FString PrefabTag;

    /** The prefab's folder in Content */
    FString PrefabLabel;

    /** True when the prefab's asset is gone */
    bool bPrefabMissing = false;

    /** The instance's root, when the entity is inside the instance */
    FString PartOf;

    /** True when the prefab's buttons can be used */
    bool bCanUsePrefab = false;

    /** True when Apply shows; a scene changes where it is open */
    bool bCanApply = false;

    /** What Revert does */
    FString RevertTooltip;

    /** What Unpack does */
    FString UnpackTooltip;
};

// A component's block: its header, and what the property grid needs to draw and edit it
struct FDetailsComponentView final
{
    /** Its name on the entity, such as "Sprite" or "Spinner-2" */
    FString Key;

    /** Its name for people */
    FString DisplayName;

    /** True while its properties are folded */
    bool bFolded = false;

    /** True when its menu offers Remove */
    bool bRemovable = false;

    /** Its reflected struct */
    const FStructInfo* Struct = nullptr;

    /** The component's memory */
    void* Component = nullptr;

    /** What the property grid needs to draw it */
    FPropertyGridContext Context;

    /** Called before the grid writes a change */
    FPropertyEditFunction OnBeforeEdit;

    /** True for a behavior's block, which has an on and off switch */
    bool bBehavior = false;

    /** For a behavior: whether it is switched on */
    bool bEnabled = false;

    /** For a behavior: what its switch does, shown when the mouse rests on it */
    FString EnabledTooltip;
};

// The components of an entity, or of several, as Details lists them
struct FDetailsComponentsView final
{
    /** A block for each shown component */
    TArray<FDetailsComponentView> Components;

    /** What Details says when the search hides every property, or empty */
    FString NoMatchText;
};

// The top of Details for several entities
struct FDetailsManyView final
{
    /** How many entities are selected */
    FString Title;

    /** The first names of the selected entities, for the tooltip */
    FString Names;
};

// A selected Outliner folder
struct FDetailsFolderView final
{
    /** The name being typed for the folder */
    FString Name;

    /** True when the typed name can be given to the folder */
    bool bCanRename = false;
};

// The top of Details while nothing is selected: the open scene
struct FWorldSettingsView final
{
    /** The scene's name */
    FString Heading;

    /** Where the scene is kept and what to do here, for the name's tooltip */
    FString Where;

    /** The name's tone: the play color while the game plays, since edits then are lost */
    EUITone HeadingTone = EUITone::Normal;

    /** The Scene type's color, for its icon */
    FColor IconColor;

    /** The settings entity, or an invalid one when the world has none */
    MEntity Settings;
};

// Details' own menu actions
enum class EDetailsAction : uint8
{
    AddComponent,    // Value: the component's display name
    RemoveComponent, // Value: the component's key
    CopyValue,
    CopyId,
    CollapseAll,
    ExpandAll,
};
