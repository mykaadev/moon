#pragma once

#include "CoreMinimal.h"
#include "DetailsPanel/Data/FDetailsData.h"
#include "Menus/Library/FMenus.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Details panel (Scene.Details): the selected entity's name,
// its Active switch and a More menu; a search over property names and Add; then each reflected
// component, foldable, with its properties under their categories and a More menu that removes
// it. Several selected entities show the components they share, and a selected Outliner folder
// its name. With nothing selected it edits the open scene's settings. It only draws
class SDetailsPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Details;

    /** The details of InEditor */
    explicit SDetailsPanel(class MEditor& InEditor);

    /** Opens the menu of components to add under Add, in the next frame */
    void OpenAddMenu();

private:
    /** Draws Details */
    void Draw();

    /** Draws the top for one entity: name, Active, More and prefab */
    void DrawHeader();

    /** Draws the More button and its menu: Copy Id, Collapse All, Expand All and Delete */
    void DrawMoreButton();

    /** Draws an instance's prefab, and what moves values between the two */
    void DrawPrefabBar(const FDetailsHeaderView& Header);

    /** Draws the search and Add */
    void DrawToolBar();

    /** Draws the components of View and the property menu */
    void DrawComponents(const FDetailsComponentsView& View);

    /** Draws a component's fold, switch, name and More menu; false when it was removed */
    [[nodiscard]] bool DrawComponentHeader(const FDetailsComponentView& Block);

    /** Draws Details for several selected entities */
    void DrawMany();

    /** Draws a selected Outliner folder */
    void DrawFolder();

    /** Draws the open scene's name and settings */
    void DrawWorldSettings();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** Details' state */
    FDetailsData Data;
};
