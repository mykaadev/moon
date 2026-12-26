#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Types/UITypes.h"
#include "World/Types/FEntity.h"

// What Details shows
enum class EDetailsPage : uint8
{
    Nothing, // Nothing is selected
    Folder,  // An Outliner folder
    One,     // One entity
    Many,    // Several entities
    Asset,   // The tab of an asset hides the viewport, with its own facts
};

// The top of Details for one entity: its name, Active, and its prefab
struct FDetailsHeaderView final
{
    /** The icon of the entity's type */
    FUIIcon Icon = EUIIcon::Box;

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

    /** Its name before the paths of its properties, as commands show them */
    FString PathName;

    /** True while its properties are folded */
    bool bFolded = false;

    /** True on the page of one entity, where it has a menu to reset, copy and remove it */
    bool bHasMenu = false;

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
    FEntity Settings;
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
    RunForEach, // The item's command, for each entity the property menu is about
};
