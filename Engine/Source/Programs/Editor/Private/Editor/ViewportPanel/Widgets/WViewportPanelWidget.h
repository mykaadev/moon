#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "Editor/ViewportPanel/Types/FViewportPaneRender.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// Draws the panel of MViewportTool
class WViewportPanelWidget final
{
public: // Functions
    /** Draws for MViewportTool, which holds what this refers to */
    WViewportPanelWidget(
        class MEditor& InEditor, FViewportData& InData, TArray<FViewportPaneRender>& InPaneRenders, TArray<int32>& InDrawnPanes, FViewportOverlayView& InMarks);

    /** Draws the panel: the scene strip, the tool bar, then each pane */
    void Draw();

private:
    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

    /** Pane Index's picture, or null before it is made */
    [[nodiscard]] class ATextureAsset* GetPicture(int32 Index) const;

    /** Draws pane Index at Size with its overlays and the mouse's work */
    [[nodiscard]] bool DrawPane(int32 Index, FVector2 Size, bool bSplit);

    /** Hands the mouse and keys over the active pane to the viewport */
    [[nodiscard]] bool HandlePaneInput(const class WUICanvasWidget& Canvas, bool bOverNavigation);

    /** Hands the mouse over the active pane to the other tools; true when one of them takes the left button */
    [[nodiscard]] bool ShareMouseWithTools(const class WUICanvasWidget& Canvas, const struct FViewportInput& Input, bool bOverNavigation);

    /** Draws the game's debug words and UI over pane Index's picture */
    void DrawGameUI(const class WUICanvasWidget& Canvas, int32 Index);

    /** Outlines pane Index while a placeable asset is dragged, and places it when dropped */
    void DrawDrop(const class WUICanvasWidget& Canvas, int32 Index, FVector2 Size);

    /** Tints the pane under a drag and says in a pill at its top what letting go does */
    void DrawDropPill(const class WUICanvasWidget& Canvas, FVector2 Size, FStringView Action);

    /** Makes the current pane's overlay for this frame and draws its words, gizmo and legend */
    void DrawOverlays(const class WUICanvasWidget& Canvas, FVector2 Size);

    /** Draws a frame around the picture while the game plays */
    void DrawPlayOverlay(const class WUICanvasWidget& Canvas, FVector2 Size);

    /** Draws the navigation disc and the view label at the bottom left; true when the mouse is on them */
    [[nodiscard]] bool DrawNavigation(const class WUICanvasWidget& Canvas, FVector2 Size);

    /** Draws a small tooltip with its bottom-left corner at BottomLeft: Text, then Key */
    void DrawNavigationTip(const class WUICanvasWidget& Canvas, FVector2 BottomLeft, FStringView Text, FStringView Key);

    /** Draws the view's name, which opens the pane's view menu, from LeftMiddle */
    [[nodiscard]] bool DrawViewLabel(const class WUICanvasWidget& Canvas, FVector2 LeftMiddle);

    /** Draws the strips over the picture: the active prefab's, and the piloted camera's */
    void DrawSceneStrip();

    /** Draws the strip under the tabs while a prefab tab is active */
    void DrawPrefabStrip(const FPrefabStripView& Prefab);

    /** Draws the strip that names the piloted camera, with the way out */
    void DrawPilotStrip(const FSceneStripView& Strip);

    /** Draws the menu of the editor's modes, such as Select and Terrain */
    void DrawModes();

    /** Draws the bar over the picture: at the left what a drag does, at the right how the view looks */
    void DrawToolBar();

    /** Draws the switch of the snap in use, and the menu of all of them */
    void DrawSnaps();

    /** Draws Snap in the menu of snaps: its switch and its sizes */
    void DrawSnap(EViewportSnap Snap);

    /** Draws the menus of the view, the view modes, the shown things and the panes, right-aligned */
    void DrawViewMenus();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The viewport's state */
    FViewportData& Data;

    /** What each pane keeps to draw, by pane */
    TArray<FViewportPaneRender>& PaneRenders;

    /** The panes drawn in this frame, whose pictures are seen */
    TArray<int32>& DrawnPanes;

    /** The marks every pane draws in this frame, made once for all of them */
    FViewportOverlayView& Marks;

    /** The size being typed or dragged in the menu of snaps, and whose it is */
    TOptional<float> SnapDraft;
    EViewportSnap DraftedSnap = EViewportSnap::Location;

    /** True while a tool, such as a brush, takes the left button over the active pane */
    bool bToolMouse = false;

    /** True while the left button, pressed on a pane, was held in the last frame */
    bool bWasHeld = false;
};
