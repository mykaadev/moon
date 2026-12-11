#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's library: its settings and commands, panes, document tabs, the mouse over the
// picture, picking what is under it, and dropping assets. Positions on the picture are in UI
// pixels unless they say pixels
//
//     FViewport::BeginFrame(Data, Editor, Size, Density);
//     const bool bMenu = FViewport::HandleInput(Data, Editor, Input, bOverNavigation);
class FViewport final
{
public: // Functions
    FViewport() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = FEditorPanels::Viewport.GetText();

    /** Registers the viewport's settings and commands */
    static void Start(FViewportData& Data, class MEditor& Editor);

    /** Removes the viewport's settings */
    static void Stop(class MEditor& Editor);

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] static FVector GetViewCenter(const FViewportData& Data);

    /** Chooses the tool */
    static void SetTool(FViewportData& Data, EViewportTool Tool) { Data.Tool = Tool; }

    /**
     * Each frame a pane draws: keeps the picture's size, frames a newly opened scene, moves a smooth move on, and runs
     * a focus that waited for the size
     */
    static void BeginFrame(FViewportData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** What the mouse did over the picture, the gizmo first, then the navigation, then picking; true when the context menu opens */
    [[nodiscard]] static bool HandleInput(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, bool bOverNavigation);

    /**
     * Finds the entity a click in the current pane would select, for its faint outline there, when the mouse, the world,
     * the selection or the document changed; none when the mouse is off the picture (bOverPicture false), over a gizmo
     * or the selection, while Alt makes a click orbit, or while the view moves
     */
    static void UpdateHover(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, bool bOverPicture);

    /** The tabs over the picture */
    [[nodiscard]] static FSceneStripView GetSceneStrip(const FViewportData& Data, class MEditor& Editor);

    /** Opens another scene, from the tabs' + */
    static void OpenOtherScene(class MEditor& Editor);

    /** How many panes the layout shows */
    [[nodiscard]] static int32 GetPaneCount(const FViewportData& Data);

    /** The layout that shows Panes panes: four from 4 up, two for 2, one otherwise */
    [[nodiscard]] static EViewportLayout GetLayout(int64 Panes);

    /** The layout that the text Panes names, such as "4"; one pane when it names no number */
    [[nodiscard]] static EViewportLayout ReadLayout(FStringView Panes);

    /** Shows one, two or four panes; new panes look from Front, Right and in perspective, at what the first pane looks at */
    static void SetLayout(FViewportData& Data, class MEditor& Editor, EViewportLayout Layout);

    /** Makes pane Index the current one, which GetPane gives */
    static void SelectPane(FViewportData& Data, int32 Index);

    /** Keeps what the game's Frame drew into a picture PictureSize pixels large: its sprite count and its camera's view */
    static void NoteGameFrame(FViewportData& Data, const struct FRenderFrame& Frame, FVector2 PictureSize);

    /** Sets the picture pixel whose light the next picture reads; unset for none */
    static void SetProbePixel(FViewportData& Data, TOptional<FVector2> Pixel) { Data.ProbePixel = Pixel; }

    /** Makes pane Index the one the commands and keys act on; another pane's held navigation disc lets go */
    static void ActivatePane(FViewportData& Data, int32 Index);

    /** What dropping the dragged asset Payload on the view would do, such as "Place Arrow.png"; empty when the view cannot take it */
    [[nodiscard]] static FString DescribeDrop(class MEditor& Editor, FStringView Payload);

    /** Places the dragged asset Payload where it was let go, at Mouse on the shown pane's picture */
    static void Drop(FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

    /** Shows what the dragged asset Payload would place under Mouse on the current pane */
    static void UpdateDropPreview(FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

    /** Stops showing the drop preview once no drag is over the view */
    static void EndDropPreview(FViewportData& Data);

    /** The layout, the active pane and every shown pane's camera */
    [[nodiscard]] static FViewportViews WriteViews(const FViewportData& Data);

    /** Takes back the panes and cameras that WriteViews gave, keeping them through the next document check */
    static void ReadViews(FViewportData& Data, class MEditor& Editor, const FViewportViews& Views);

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

    /** True while snap Snap is on: 0 location, 1 rotation, 2 scale */
    [[nodiscard]] static bool IsSnapping(const FViewportData& Data, int32 Snap);

    /** Switches snap Snap on or off: 0 location, 1 rotation, 2 scale */
    static void ToggleSnap(FViewportData& Data, int32 Snap);

    /** True while the gizmo's handles follow the selection's own axes, not the world's */
    [[nodiscard]] static bool IsLocalSpace(const FViewportData& Data) { return Data.Space == EGizmoSpace::Local; }

    /** Switches the gizmo's handles between the world's axes and the selection's own */
    static void ToggleSpace(FViewportData& Data)
    {
        Data.Space = Data.Space == EGizmoSpace::Local ? EGizmoSpace::World : EGizmoSpace::Local;
    }

private:
    /**
     * The entity under the picture pixel Screen: a badge, the top sprite, the nearest mesh, else a marker; Traced is a
     * mesh hit already found, or null. bWait reads a mesh's triangles from disk when they are not loaded; without it the
     * mesh's box stands for them until they arrive
     */
    [[nodiscard]] static MEntity Pick(
        FViewportData& Data, class MEditor& Editor, FVector2 Screen, const struct FMeshHit* Traced, bool bWait);

    /** The entity nearest the picture point Mouse while the game plays, through the game's camera */
    [[nodiscard]] static MEntity PickInPlay(const FViewportData& Data, class MEditor& Editor, FVector2 Mouse);
};
