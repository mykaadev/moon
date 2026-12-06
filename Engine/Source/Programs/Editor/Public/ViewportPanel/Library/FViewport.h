#pragma once

#include "Commands/MCommands.h"
#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's library: its commands, panes, documents and menus, picking what is under the
// mouse, dropping assets, the sprites, the grid and everything drawn over the picture as the
// view sees them. Positions on the picture are in UI pixels unless they say pixels
class FViewport final
{
public: // Functions
    FViewport() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = "Scene.Viewport";

    /** Registers the shown-things and fly speed settings and the tool and view commands */
    static void Start(FViewportData& Data, class MEditor& Editor);

    /** Removes them */
    static void Stop(class MEditor& Editor);

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] static FVector GetViewCenter(const FViewportData& Data);

    /** Chooses the tool */
    static void SetTool(FViewportData& Data, EViewportTool Tool) { Data.Tool = Tool; }

    /** Each frame the panel draws a pane: keeps the picture's size; a scene that opens with meshes shows them in perspective, any other its 2D plane, top-down from above or a side view from the front; moves a smooth move on; runs a focus or a pilot's fit that waited for the picture's size */
    static void BeginFrame(FViewportData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** What the mouse did over the picture: the gizmo takes it first, then the navigation. A click picks, with Ctrl adding to the selection; a right click picks and keeps the spot under the mouse. True when the context menu opens */
    [[nodiscard]] static bool HandleInput(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, bool bOverNavigation);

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
    static void Drop(FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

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

    /** The view mode that every view draws, game and editor alike, such as "lit" or "wireframe"; empty without debug drawing */
    [[nodiscard]] static FStringView GetMode(class MEditor& Editor);

    /** Switches every view to the view mode named Mode; false when there is no mode of that name */
    static bool SetMode(class MEditor& Editor, FStringView Mode);

    /** The view modes the bar offers: lit, unlit, wireframe, lighting and complexity, those that exist, in that order */
    [[nodiscard]] static TArray<const FDebugCategory*> GetBarModes(class MEditor& Editor);

    /** The Show menu: the viewport's own things, then the view modes and the debug drawing, by group */
    [[nodiscard]] static TArray<FMenuItem> BuildShowMenu(const FViewportData& Data, class MEditor& Editor);

    /** Adds to Items the view modes, then the debug drawing by group, which every view shares and RunMenuItem runs */
    static void AddDebugItems(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** The right-click menu: placing at the spot, the selection's transform, folders and the view */
    [[nodiscard]] static TArray<FMenuItem> BuildContextMenu(const FViewportData& Data, class MEditor& Editor);

    /** The view menu of the navigation gizmo */
    [[nodiscard]] static TArray<FMenuItem> BuildViewMenu(const FViewportData& Data);

    /** Runs what was chosen in one of the viewport's menus */
    [[nodiscard]] static FMenus::FRunResult RunMenuItem(FViewportData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

    // What is drawn

    /** The sprites of the shown world as the view sees them, sorted for drawing; Find gives a sprite's texture */
    [[nodiscard]] static TArray<FSpriteQuad> GatherSprites(FViewportData& Data, class MEditor& Editor, const TFunction<const class MTexture*(FAssetId)>& Find);

    /** The drop preview's sprites, faded, sorted for drawing, as every pane shows them; empty when there is none */
    [[nodiscard]] static TArray<FSpriteQuad> GatherDropPreview(FViewportData& Data, class MEditor& Editor, const TFunction<const class MTexture*(FAssetId)>& Find);

    /** The grid's lines in the world, one pixel wide at the view's density, in LineColor and the axes in theirs, tested against the scene: in perspective on Plane around the eye's foot, a step of a tenth of the power of ten at or below the eye's height with the ten-times step over it, the finer one fading out as the eye rises toward the next power; in the flat views on the view's own plane behind everything, stepped the same by the half height it shows */
    [[nodiscard]] static TArray<FDebugShape> GetGridLines(const FViewportData& Data, const struct FScenePlane& Plane, FColor LineColor);

    /** The picture's background: the scene's color, or Base */
    [[nodiscard]] static FColor GetBackground(class MEditor& Editor, FColor Base);

    /** The marker of the selection while the game plays through a flat camera: its place, and its radius in the world */
    [[nodiscard]] static bool GetPlaySelection(const FViewportData& Data, class MEditor& Editor, FVector2& OutPlace, float& OutRadius);

    /** The marks every pane draws, the same in each: a badge on every light and camera and a dot on what shows nothing else, in Faint or Accent when selected, the prefab's pivot, and the selected sprites' bounds in Accent */
    [[nodiscard]] static FViewportOverlayView GetMarks(const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /** What the current pane draws over its picture while editing, apart from the marks: the grid in GridColor, camera frames and the selection's lines in the scene, the texts and the gizmo on the canvas */
    [[nodiscard]] static FViewportOverlayView GetOverlay(const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint, FColor GridColor);

    /** What the picture says while the game plays */
    [[nodiscard]] static FPlayOverlayView GetPlayOverlay(const FViewportData& Data, class MEditor& Editor);

    /** Whether the gizmo's handles follow the world's axes or the selection's own, and switching them */
    [[nodiscard]] static bool IsLocalSpace(const FViewportData& Data) { return Data.Space == EGizmoSpace::Local; }
    static void ToggleSpace(FViewportData& Data) { Data.Space = Data.Space == EGizmoSpace::Local ? EGizmoSpace::World : EGizmoSpace::Local; }

private:
    /** The session's debug drawing, or null */
    [[nodiscard]] static class MDebugDraw* GetDebug(class MEditor& Editor);

    /** Registers Command, which moves or reads the view: before it runs, the open document gets its first look, so what it does before the first frame stays */
    static void RegisterViewCommand(FViewportData& Data, class MEditor& Editor, FCommandDesc Command);

    /** Where Location shows on the canvas, in UI pixels */
    [[nodiscard]] static FCameraPoint ToCanvas(const FViewportData& Data, const FVector& Location);

    /** The shown thing at Index, as a flag of Data */
    [[nodiscard]] static bool& GetShown(FViewportData& Data, int32 Index);

    /** Saves the shown things in the user's settings */
    static void SaveShown(FViewportData& Data, class MEditor& Editor);

    /** The entity under the picture point Screen, in its pixels: in perspective a light's or a camera's badge, then the sprite on top, the nearest mesh, otherwise the nearest marker; Traced is the mesh already found under Screen, or null to look for it */
    [[nodiscard]] static MEntity Pick(FViewportData& Data, class MEditor& Editor, FVector2 Screen, const struct FMeshHit* Traced);

    /** The entity nearest the picture point Mouse while the game plays, through the game's camera */
    [[nodiscard]] static MEntity PickInPlay(const FViewportData& Data, class MEditor& Editor, FVector2 Mouse);

    /** The finer grid's step for a view Height centimeters above its plane, and in OutFade how strongly it shows, from 1 at a power of ten to 0 at the next */
    [[nodiscard]] static float GetGridSpacing(float Height, float& OutFade);

    /** Adds the grid lines a step of Spacing apart within Reach of Center, in the coordinates along AxisX and AxisY from Origin, Thickness pixels wide; bSkipTenths leaves out every tenth line, which the next level draws */
    static void AddGridLevel(TArray<FDebugShape>& Lines, const FVector& Origin, const FVector& AxisX, const FVector& AxisY, FVector2 Center, FVector2 Reach, float Spacing, bool bSkipTenths, FColor Color, float Thickness);

    /** The color of the world axis nearest Direction, for the grid's lines through the origin */
    [[nodiscard]] static FColor GetAxisLineColor(const FVector& Direction);

    /** True while Debug shows the still colliders or the moving bodies */
    [[nodiscard]] static bool IsCollisionShown(const class MDebugDraw& Debug);

    /** The sprites of World on the shown world's plane as the view sees them, sorted for drawing; bEditWorld skips what the editor hides */
    [[nodiscard]] static TArray<FSpriteQuad> GatherWorldSprites(FViewportData& Data, class MEditor& Editor, class MWorld& World, bool bEditWorld, const TFunction<const class MTexture*(FAssetId)>& Find);
};
