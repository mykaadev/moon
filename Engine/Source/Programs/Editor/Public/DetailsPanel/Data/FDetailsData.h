#pragma once

#include "Common/Data/PropertyGridData.h"
#include "CoreMinimal.h"
#include "UI/EUIIcon.h"
#include "World/MWorld.h"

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
    FEntity Entity{};

    /** How commands named the entity when the edit began */
    FString Reference{};

    /** The other selected entities, which take the same changes */
    TArray<FEntity> Others{};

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
};

// The top of Details for one entity: its name, Active, id and place, and its prefab
struct FDetailsHeaderView final
{
    EUIIcon Icon = EUIIcon::Entity;
    FString Name{};
    bool bActive = true;
    FString ActiveTooltip{};
    FString IdText{};
    bool bHasId = false;
    FString Place{};

    /** For an instance: the tag, the prefab, a line when the entity is inside the instance, and what its buttons say */
    bool bPrefab = false;
    FString PrefabTag{};
    FString PrefabLabel{};
    bool bPrefabMissing = false;
    FString PartOf{};
    bool bCanUsePrefab = false;
    bool bCanApply = false;
    FString RevertTooltip{};
    FString UnpackTooltip{};
};

// A component's block: its header, and what the property grid needs to draw and edit it
struct FDetailsComponentView final
{
    FString TypeName{};
    FString DisplayName{};
    bool bChanged = false;
    bool bFolded = false;
    bool bRemovable = false;
    FString RemoveTooltip{};
    const FStructInfo* Struct = nullptr;
    void* Component = nullptr;
    FPropertyGridContext Context{};
    FPropertyEditFunction OnBeforeEdit{};
};

// The components of an entity, or of several, as Details lists them
struct FDetailsComponentsView final
{
    TArray<FDetailsComponentView> Components{};

    /** What Details says when a search or a filter hides every property, or empty */
    FString NoMatchText{};

    /** The components that reflection does not describe, by name; shown while no search or filter is on */
    TArray<FString> Others{};
};

// The top of Details for several entities
struct FDetailsManyView final
{
    FString Title{};
    FString Names{};
    FString DeleteLabel{};
};

// A selected Outliner folder
struct FDetailsFolderView final
{
    FString Name{};
    FString CountLine{};
    bool bCanRename = false;
};

// The top of World Settings
struct FWorldSettingsView final
{
    FString Heading{};
    FString Where{};
    bool bPlaying = false;

    /** The settings entity, or an invalid one when the world has none */
    FEntity Settings{};
};

// Details' own menu actions
enum class EDetailsAction : uint8
{
    AddComponent,  // Value: the component's display name
    CopyValue,
    CopyPath,
    ShowSource,
};

// Details' state: the one source of truth for the tool, which only its library reads and writes
struct FDetailsData final
{
    /** The property search, and the Changed filter */
    FString Search{};
    bool bChangedOnly = false;

    /** The components that are folded, by type name */
    TArray<FString> Folded{};

    /** The edit that is open while a field is held */
    TOptional<FDetailsEdit> Edit{};

    /** While several entities are edited together, the ones besides the primary, which an edit that begins takes in too */
    TArray<FEntity> EditOthers{};

    /** The paths whose "Multiple Values" was clicked, for the selection RevealedFor */
    TArray<FString> RevealedPaths{};
    TArray<FEntity> RevealedFor{};

    /** The paths changed while the current component's grid drew, which go to the other selected entities */
    TArray<FString> ChangedNow{};

    /** The property whose label was right-clicked, for its menu, and whether the menu opens next */
    FEntity ContextEntity{};
    FString ContextPath{};
    bool bOpenPropertyMenu = false;

    /** The name typed for the selected folder, and the folder it was typed for */
    FString FolderName{};
    FString FolderNameOf{};
};
