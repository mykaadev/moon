#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's library: the view camera and the commands that move it, the tools and the
// gizmo that moves, turns and scales the selection (with snapping, the other selected entities
// carried along, and one transaction per drag), picking what is under the mouse, the sprites,
// the grid and everything drawn over the picture as the view sees them, the navigation gizmo,
// and the viewport's menus. Positions on the picture are in UI pixels unless they say pixels
class FViewport final
{
public: // Functions
    FViewport() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = "Scene.Viewport";

    /** The axes' colors: X red, Y green, Z blue */
    [[nodiscard]] static FColor GetAxisColor(int32 Axis);

    /** Registers the shown-things setting and the tool and view commands */
    static void Start(FViewportData& Data, class MEditor& Editor);

    /** Removes them */
    static void Stop(class MEditor& Editor);

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] static FVector GetViewCenter(const FViewportData& Data);

    /** Looks from View, keeping how large the world shows; or chooses the tool */
    static void SetView(FViewportData& Data, EEditorView View) { Data.View.SwitchView(View, Data.PictureSize); }
    static void SetTool(FViewportData& Data, EViewportTool Tool) { Data.Tool = Tool; }

    /** Looks at the scene's 2D plane: from the top for a top-down scene, from the front for a side view */
    static void SetPlaneView(FViewportData& Data, class MEditor& Editor);

    /** Moves the view so the selected entities fill it */
    static void FocusSelection(FViewportData& Data, class MEditor& Editor);

    /** Each frame the panel draws: keeps the picture's size; a scene that opens with meshes shows them in perspective, any other its 2D plane, top-down from above or a side view from the front */
    static void BeginFrame(FViewportData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** What the mouse did over the picture: in perspective the right button looks and flies with W, A, S, D, Q and E, Alt and the left button orbit, the middle button pans; orthographic views pan with the right or middle button; the wheel zooms. A click picks, with Ctrl adding to the selection; a right click picks and keeps the spot. True when the context menu opens */
    [[nodiscard]] static bool HandleInput(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, bool bGizmo, bool bOverNavigation);

    /** Starts, follows and ends a drag of the gizmo; true while the mouse works the gizmo */
    [[nodiscard]] static bool UpdateGizmo(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    // The strip and the bar

    /** The tab over the picture, and opening another scene from its + */
    [[nodiscard]] static FSceneStripView GetSceneStrip(const FViewportData& Data, class MEditor& Editor);
    static void OpenOtherScene(class MEditor& Editor);

    /** How many panes the layout shows */
    [[nodiscard]] static int32 GetPaneCount(const FViewportData& Data);

    /** Shows one, two or four panes; new panes look from Front, Right and in perspective, at what the first pane looks at */
    static void SetLayout(FViewportData& Data, class MEditor& Editor, EViewportLayout Layout);

    /** Makes pane Index the current one, whose camera and picture size View and PictureSize then hold */
    static void SelectPane(FViewportData& Data, int32 Index);

    /** Makes pane Index the one the commands and keys act on */
    static void ActivatePane(FViewportData& Data, int32 Index) { Data.ActivePane = Index; }

    /** What dropping the dragged asset Payload on the view would do, such as "Place Arrow.png"; empty when the view cannot take it */
    [[nodiscard]] static FString DescribeDrop(const FViewportData& Data, class MEditor& Editor, FStringView Payload);

    /** Places the dragged asset Payload where it was let go, at Mouse on the shown pane's picture */
    static void Drop(const FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

    /** Shows what the dragged asset Payload would place under Mouse on the current pane */
    static void UpdateDropPreview(FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

    /** Stops showing the drop preview once no drag is over the view */
    static void EndDropPreview(FViewportData& Data);

    /** The panes and their cameras as text, the active pane first after the count: "Count;Active;View;View..." */
    [[nodiscard]] static FString WriteViews(FViewportData& Data);

    /** Takes the panes and their cameras back from WriteViews's text, keeping them through the next document check */
    static void ReadViews(FViewportData& Data, class MEditor& Editor, FStringView Text);

    /** The layout menu: one, two or four panes */
    [[nodiscard]] static TArray<FMenuItem> BuildLayoutMenu(const FViewportData& Data);

    /** Keeps the active pane's view in bookmark Slot of the active document */
    static TResult<FCommandResult> SetBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

    /** Moves the active pane's view to bookmark Slot of the active document */
    static TResult<FCommandResult> GoToBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

    /** Looks through the camera entity Camera: the view takes its place and size, and moving or zooming the view moves it */
    static void Pilot(FViewportData& Data, class MEditor& Editor, MEntity Camera);

    /** Stops piloting; the camera stays where the view left it */
    static void StopPiloting(FViewportData& Data) { Data.Piloted = FEntityId(); }

    /** Writes the view's place and zoom into the piloted camera, through property.set, once a drag or a turn of the wheel ends. bDragging is true while a mouse button moves the view */
    static void UpdatePilot(FViewportData& Data, class MEditor& Editor, bool bDragging);

    /** Shows the active prefab in the Content Browser, through content.browse */
    static void BrowseToPrefab(class MEditor& Editor);

    /** Shows or hides the colliders of still and moving bodies, and the triggers */
    static void ToggleCollision(class MEditor& Editor);

    /** Shows or hides the active prefab's origin */
    static void TogglePivot(FViewportData& Data) { Data.bShowPivot = !Data.bShowPivot; }

    /** Shows the document of tab Index in the panels */
    static void ActivateDocument(class MEditor& Editor, int32 Index);

    /** Closes the prefab tab Index; one with unsaved changes waits until ConfirmClose. True when it waits */
    [[nodiscard]] static bool RequestClose(FViewportData& Data, class MEditor& Editor, int32 Index);

    /** Closes the tab that waits, losing its unsaved changes; or forgets it, when bClose is false */
    static void ConfirmClose(FViewportData& Data, class MEditor& Editor, bool bClose);

    /** The name of the tab that waits to close */
    [[nodiscard]] static FString GetPendingCloseName(const FViewportData& Data, class MEditor& Editor);

    /** The tools' buttons */
    [[nodiscard]] static TArray<FViewportToolView> GetTools(const FViewportData& Data);

    /** The snaps, and switching them: 0 location, 1 rotation, 2 scale */
    [[nodiscard]] static bool IsSnapping(const FViewportData& Data, int32 Snap);
    static void ToggleSnap(FViewportData& Data, int32 Snap);

    /** The view mode's index, and choosing one: Lit, Unlit or Wireframe */
    [[nodiscard]] static int32 GetMode(const FViewportData& Data) { return static_cast<int32>(Data.Mode); }
    static void SetMode(FViewportData& Data, int32 Mode) { Data.Mode = static_cast<EViewMode>(Mode); }

    /** The Show menu: the viewport's own things, then the debug drawing by group */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FViewportData& Data, class MEditor& Editor);

    /** The right-click menu: placing at the spot, the selection's transform, folders and the view */
    [[nodiscard]] static TArray<FMenuItem> BuildContextMenu(const FViewportData& Data, class MEditor& Editor);

    /** The view menu of the navigation gizmo */
    [[nodiscard]] static TArray<FMenuItem> BuildViewMenu(const FViewportData& Data);

    /** Runs what was chosen in one of the viewport's menus */
    [[nodiscard]] static FMenus::FRunResult RunMenuItem(FViewportData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

    // What is drawn

    /** The sprites of the shown world as the view sees them, sorted for drawing; Find gives a sprite's texture */
    [[nodiscard]] static TArray<FSpriteQuad> GatherSprites(FViewportData& Data, class MEditor& Editor, const TFunction<const class MTexture*(FAssetId)>& Find);

    /** The drop preview's sprites on the current pane, faded, sorted for drawing; empty when there is none */
    [[nodiscard]] static TArray<FSpriteQuad> GatherDropPreview(FViewportData& Data, class MEditor& Editor, const TFunction<const class MTexture*(FAssetId)>& Find);

    /** The grid's lines on the picture, in its pixels: a line every meter (or ten), and the axes */
    [[nodiscard]] static TArray<FGridLine> GetGridLines(const FViewportData& Data, FColor LineColor);

    /** The picture's background: the scene's color, or Base */
    [[nodiscard]] static FColor GetBackground(class MEditor& Editor, FColor Base);

    /** The marker of the selection while the game plays through a flat camera: its place, and its radius in the world */
    [[nodiscard]] static bool GetPlaySelection(const FViewportData& Data, class MEditor& Editor, FVector2& OutPlace, float& OutRadius);

    /** Everything drawn over the picture while editing */
    [[nodiscard]] static FViewportOverlayView GetOverlay(const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /** What the picture says while the game plays */
    [[nodiscard]] static FPlayOverlayView GetPlayOverlay(const FViewportData& Data, class MEditor& Editor);

    /** The balls of the navigation gizmo, the far ones first, each at its offset from the middle in units of the gizmo's reach */
    [[nodiscard]] static TArray<FNavigationBall> GetNavigation(const FViewportData& Data);

    /** The view's name with its menu's arrow, and how to move in it */
    [[nodiscard]] static FString GetViewLabel(const FViewportData& Data);
    [[nodiscard]] static FString GetMoveHint(const FViewportData& Data);

    /** Whether the gizmo's handles follow the world's axes or the selection's own, and switching them */
    [[nodiscard]] static bool IsLocalSpace(const FViewportData& Data) { return Data.Space == EGizmoSpace::Local; }
    static void ToggleSpace(FViewportData& Data) { Data.Space = Data.Space == EGizmoSpace::Local ? EGizmoSpace::World : EGizmoSpace::Local; }

private:
    /** True while Debug shows the still colliders or the moving bodies */
    [[nodiscard]] static bool IsCollisionShown(const class MDebugDraw& Debug);

    /** The sprites of World on the shown world's plane as the view sees them, sorted for drawing; bEditWorld skips what the editor hides */
    [[nodiscard]] static TArray<FSpriteQuad> GatherWorldSprites(FViewportData& Data, class MEditor& Editor, class MWorld& World, bool bEditWorld, const TFunction<const class MTexture*(FAssetId)>& Find);
};
