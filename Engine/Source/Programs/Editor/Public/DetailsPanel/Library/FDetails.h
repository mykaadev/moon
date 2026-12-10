#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "DetailsPanel/Data/FDetailsData.h"

// Details' library: what Details shows for the selection (one entity, several, or an Outliner
// folder) and for the scene's World Settings, and every change. In the edit world, each edit is
// one transaction, from the press on a field to its release; an edit to several entities goes to
// all of them. The play world keeps no history
class FDetails final
{
public: // Functions
    FDetails() = delete;

    /** The id of the Details panel */
    static constexpr FStringView DetailsPanelId = "Scene.Details";

    /** The id of the World Settings panel */
    static constexpr FStringView WorldSettingsPanelId = "Scene.WorldSettings";

    /**
     * Each frame, before drawing Details: ends an edit of an entity no longer selected, and forgets revealed values of
     * another selection
     */
    static void BeginFrame(FDetailsData& Data, class MEditor& Editor);

    /** Ends the open edit when no field is held any more; bFieldHeld from the UI */
    static void EndFrame(FDetailsData& Data, class MEditor& Editor, bool bFieldHeld);

    /** What Details shows: the Asset Viewer's note while it is in front, else the selection */
    [[nodiscard]] static EDetailsPage GetPage(class MEditor& Editor);

    /** The line Details shows while the Asset Viewer is in front, which says where the asset's facts are */
    [[nodiscard]] static FString GetViewedAssetText(class MEditor& Editor);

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
    [[nodiscard]] static FRunResult CopyId(class MEditor& Editor);

    /** Browse to Asset for the instance's prefab: the Content Browser shows it selected */
    static void BrowseToPrefab(class MEditor& Editor);

    /** Takes the entity back to its prefab's values */
    static void RevertToPrefab(class MEditor& Editor);

    /** Writes the instance's values into its prefab */
    [[nodiscard]] static FRunResult ApplyToPrefab(class MEditor& Editor);

    /** Makes the instance's entities plain entities */
    static void Unpack(class MEditor& Editor);

    /** The search over property names */
    [[nodiscard]] static const FString& GetSearch(const FDetailsData& Data) { return Data.Search; }

    /** Keeps the typed search */
    static void SetSearch(FDetailsData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** True while only changed values show */
    [[nodiscard]] static bool IsChangedOnly(const FDetailsData& Data) { return Data.bChangedOnly; }

    /** Shows only changed values, or every value */
    static void ToggleChangedOnly(FDetailsData& Data) { Data.bChangedOnly = !Data.bChangedOnly; }

    /** The Add menu: each registered component the entity does not have */
    [[nodiscard]] static TArray<FMenuItem> BuildAddMenu(class MEditor& Editor);

    /** The components of the primary selected entity, filtered by the search and Changed */
    [[nodiscard]] static FDetailsComponentsView GetComponents(FDetailsData& Data, class MEditor& Editor);

    /** Switches the behavior of Block on or off, as one undoable edit */
    static void SetBehaviorEnabled(FDetailsData& Data, class MEditor& Editor, const struct FDetailsComponentView& Block, bool bEnabled);

    /** Folds a component's properties, or shows them */
    static void ToggleFolded(FDetailsData& Data, FStringView Key);

    /** Removes the component of View from the selected entity */
    static void RemoveComponent(class MEditor& Editor, const FDetailsComponentView& View);

    /**
     * After a component's grid changed a value: the entity jumps there instead of sliding, and several selected
     * entities take the change
     */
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

    /** Keeps the name typed for the folder */
    static void SetFolderName(FDetailsData& Data, FStringView Name) { Data.FolderName = FString(Name); }

    /** Gives the folder the typed name */
    static void RenameFolder(FDetailsData& Data, class MEditor& Editor);

    // World Settings

    /** The top of World Settings, with the settings entity */
    [[nodiscard]] static FWorldSettingsView GetWorldSettings(FDetailsData& Data, class MEditor& Editor);

    /** The settings entity's components, never filtered */
    [[nodiscard]] static FDetailsComponentsView GetSettingsComponents(FDetailsData& Data, class MEditor& Editor, MEntity Settings);

    /** Ends an edit of the settings when no field is held */
    static void EndSettingsFrame(FDetailsData& Data, class MEditor& Editor, MEntity Settings, bool bFieldHeld);

    // The property menu

    /** True once after a property's label was right-clicked, so its menu opens */
    [[nodiscard]] static bool TakePropertyMenuRequest(FDetailsData& Data);

    /** The menu of the right-clicked property */
    [[nodiscard]] static TArray<FMenuItem> BuildPropertyMenu(const FDetailsData& Data, class MEditor& Editor);

    /** Runs what was chosen in the Add menu or the property menu */
    [[nodiscard]] static FRunResult RunMenuItem(FDetailsData& Data, class MEditor& Editor, const FMenuItem& Item);
};
