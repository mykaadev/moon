#pragma once

#include "Common/Data/MenuItem.h"
#include "Common/Library/Menus.h"
#include "CoreMinimal.h"
#include "DetailsPanel/Data/DetailsData.h"

// Details' library: what Details shows for the selection (one entity, several, or an Outliner
// folder) and for the scene's World Settings; the components and the property grid's context
// for each; and every change. In the edit world, each edit is one transaction, from the press on
// a field to its release, with the commands that make the same change; an edit to several
// entities goes to all of them. The play world keeps no history
//
// Owner of:   nothing; the state is FDetailsData, which the caller keeps
// Writes:     the FDetailsData passed in; the shown world, through commands and transactions in the edit world
// Reads:      the editor's selection, worlds, prefabs, scene and component types
// Events:     none
// Uses:       the editor, its commands and transactions, FProperties, FMenus
// Saved:      nothing
class FDetails final
{
public: // Functions
    FDetails() = delete;

    /** The ids of the panels */
    static constexpr FStringView DetailsPanelId = "Scene.Details";
    static constexpr FStringView WorldSettingsPanelId = "Scene.WorldSettings";

    /** Each frame, before drawing Details: ends an edit of an entity no longer selected, and forgets revealed values of another selection */
    static void BeginFrame(FDetailsData& Data, class MEditor& Editor);

    /** Ends the open edit when no field is held any more; bFieldHeld from the UI */
    static void EndFrame(FDetailsData& Data, class MEditor& Editor, bool bFieldHeld);

    /** What Details shows */
    [[nodiscard]] static EDetailsPage GetPage(class MEditor& Editor);

    /** The banner while the game plays, or empty */
    [[nodiscard]] static FStringView GetPlayingBanner(class MEditor& Editor);

    // One entity

    /** The top for the primary selected entity */
    [[nodiscard]] static FDetailsHeaderView GetHeader(class MEditor& Editor);

    /** Renames the entity as its name is typed, in one transaction until the field is let go */
    static void Rename(FDetailsData& Data, class MEditor& Editor, FStringView Name);

    /** Switches the entity on or off */
    static void SetActive(class MEditor& Editor, bool bActive);

    /** Puts the entity's id on the clipboard */
    [[nodiscard]] static FMenus::FRunResult CopyId(class MEditor& Editor);

    /** The instance's prefab: select its asset, revert the entity to it, apply the instance to it, unpack the instance */
    static void SelectPrefabAsset(class MEditor& Editor);
    static void RevertToPrefab(class MEditor& Editor);
    [[nodiscard]] static FMenus::FRunResult ApplyToPrefab(class MEditor& Editor);
    static void Unpack(class MEditor& Editor);

    /** The search over property names, and typing it */
    [[nodiscard]] static const FString& GetSearch(const FDetailsData& Data) { return Data.Search; }
    static void SetSearch(FDetailsData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** True while only changed values show, and switching it */
    [[nodiscard]] static bool IsChangedOnly(const FDetailsData& Data) { return Data.bChangedOnly; }
    static void ToggleChangedOnly(FDetailsData& Data) { Data.bChangedOnly = !Data.bChangedOnly; }

    /** The Add menu: each registered component the entity does not have */
    [[nodiscard]] static TArray<FMenuItem> BuildAddMenu(class MEditor& Editor);

    /** The components of the primary selected entity, filtered by the search and Changed */
    [[nodiscard]] static FDetailsComponentsView GetComponents(FDetailsData& Data, class MEditor& Editor);

    /** Folds a component's properties, or shows them */
    static void ToggleFolded(FDetailsData& Data, FStringView TypeName);

    /** Removes the component TypeName from the entity of View */
    static void RemoveComponent(class MEditor& Editor, const FDetailsComponentView& View);

    /** After a component's grid changed a value: the entity jumps there instead of sliding, and several selected entities take the change */
    static void AfterEdit(FDetailsData& Data, class MEditor& Editor);

    /** Destroys the selected entities and their children */
    static void DeleteSelection(class MEditor& Editor);

    // Several entities

    /** The top for several selected entities */
    [[nodiscard]] static FDetailsManyView GetMany(class MEditor& Editor);

    /** The components that every selected entity has, with the primary's values; values that differ show as such */
    [[nodiscard]] static FDetailsComponentsView GetSharedComponents(FDetailsData& Data, class MEditor& Editor);

    // A folder

    /** The selected folder, with the name being typed */
    [[nodiscard]] static FDetailsFolderView GetFolder(FDetailsData& Data, class MEditor& Editor);

    /** Keeps the name typed for the folder, and renames it */
    static void SetFolderName(FDetailsData& Data, FStringView Name) { Data.FolderName = FString(Name); }
    static void RenameFolder(FDetailsData& Data, class MEditor& Editor);

    // World Settings

    /** The top of World Settings, with the settings entity */
    [[nodiscard]] static FWorldSettingsView GetWorldSettings(FDetailsData& Data, class MEditor& Editor);

    /** The settings entity's components, never filtered */
    [[nodiscard]] static FDetailsComponentsView GetSettingsComponents(FDetailsData& Data, class MEditor& Editor, FEntity Settings);

    /** Ends an edit of the settings when no field is held */
    static void EndSettingsFrame(FDetailsData& Data, class MEditor& Editor, FEntity Settings, bool bFieldHeld);

    // The property menu

    /** True once after a property's label was right-clicked, so its menu opens */
    [[nodiscard]] static bool TakePropertyMenuRequest(FDetailsData& Data);

    /** The menu of the right-clicked property */
    [[nodiscard]] static TArray<FMenuItem> BuildPropertyMenu(const FDetailsData& Data, class MEditor& Editor);

    /** Runs what was chosen in the Add menu or the property menu */
    [[nodiscard]] static FMenus::FRunResult RunMenuItem(FDetailsData& Data, class MEditor& Editor, const FMenuItem& Item);
};
