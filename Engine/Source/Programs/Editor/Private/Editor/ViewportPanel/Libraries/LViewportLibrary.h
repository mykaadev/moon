#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"

// The viewport's library: settings, commands, panes, tabs, mouse, picking and asset drops
class LViewportLibrary final
{
public: // Functions
    LViewportLibrary() = delete;

    /** Reads what the user's settings keep, and registers the snaps' settings and the commands */
    static void Start(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** Removes the snaps' settings */
    static void Stop(class MEditor& Editor);

    /** The world point that the view looks at, in its middle */
    [[nodiscard]] static FVector GetViewCenter(const FViewportData& Data);

    /** Chooses the tool */
    static void SetTool(FViewportData& Data, EViewportTool Tool) { Data.Tool = Tool; }

    /** Each frame a pane draws: keeps the picture size, frames a new scene, advances smooth moves */
    static void BeginFrame(FViewportData& Data, class MEditor& Editor, FVector2 Size, float Density);

    /** What the mouse did over the picture; true when the context menu opens */
    [[nodiscard]] static bool HandleInput(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, bool bOverNavigation);

    /** Finds the entity a click in the current pane would select, for its faint outline */
    static void UpdateHover(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input, bool bOverPicture);

    /** The strips over the picture */
    [[nodiscard]] static FSceneStripView GetSceneStrip(const FViewportData& Data, class MEditor& Editor);

    /** Opens another scene, from the documents' + */
    static void OpenOtherScene(class MEditor& Editor);

    /** How many panes the layout shows */
    [[nodiscard]] static int32 GetPaneCount(const FViewportData& Data);

    /** The layout that shows Panes panes: four from 4 up, two for 2, one otherwise */
    [[nodiscard]] static EViewportLayout GetLayout(int64 Panes);

    /** The layout that the text Panes names, such as "4"; one pane when it names no number */
    [[nodiscard]] static EViewportLayout ReadLayout(FStringView Panes);

    /** Shows one, two or four panes; new panes look from Front, Right and in perspective */
    static void SetLayout(FViewportData& Data, class MEditor& Editor, EViewportLayout Layout);

    /** Makes pane Index the current one, which GetPane gives */
    static void SelectPane(FViewportData& Data, int32 Index);

    /** Keeps the game's Frame sprite count and camera view for a picture PictureSize pixels large */
    static void NoteGameFrame(FViewportData& Data, const struct FRenderFrame& Frame, FVector2 PictureSize);

    /** Sets the picture pixel whose light the next picture reads; unset for none */
    static void SetProbePixel(FViewportData& Data, TOptional<FVector2> Pixel) { Data.ProbePixel = Pixel; }

    /** Makes pane Index the one the commands and keys act on */
    static void ActivatePane(FViewportData& Data, int32 Index);

    /** What dropping the dragged asset Payload on the view would do */
    [[nodiscard]] static FString DescribeDrop(class MEditor& Editor, FStringView Payload);

    /** Places the dragged asset Payload where it was let go, at Mouse on the shown pane's picture */
    static void Drop(FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

    /** Shows what the dragged asset Payload would place under Mouse on the current pane */
    static void UpdateDropPreview(FViewportData& Data, class MEditor& Editor, FStringView Payload, FVector2 Mouse);

    /** Stops showing the drop preview once no drag is over the view */
    static void EndDropPreview(FViewportData& Data);

    /** The layout, the active pane and every shown pane's camera */
    [[nodiscard]] static FViewportViews WriteViews(const FViewportData& Data);

    /** Takes back the panes and cameras that WriteViews gave */
    static void ReadViews(FViewportData& Data, class MEditor& Editor, const FViewportViews& Views);

    /** Shows or hides the active prefab's origin */
    static void TogglePivot(FViewportData& Data) { Data.bShowPivot = !Data.bShowPivot; }

    /** Shows the document of tab Index in the panels */
    static void ActivateDocument(class MEditor& Editor, int32 Index);

    /** True while the gizmo's handles follow the selection's own axes, not the world's */
    [[nodiscard]] static bool IsLocalSpace(const FViewportData& Data) { return Data.Space == EGizmoSpace::Local; }

    /** Switches the gizmo's handles between the world's axes and the selection's own */
    static void ToggleSpace(FViewportData& Data)
    {
        Data.Space = Data.Space == EGizmoSpace::Local ? EGizmoSpace::World : EGizmoSpace::Local;
    }

    /** True while a press on the picture is for the game: it runs in view, and its mouse is not freed */
    [[nodiscard]] static bool IsMouseForGame(class MEditor& Editor);

private:
    /** The entity under the picture pixel Screen; bWait reads unloaded mesh triangles from disk */
    [[nodiscard]] static FEntity Pick(
        FViewportData& Data, class MEditor& Editor, FVector2 Screen, const struct FMeshHit* Traced, bool bWait);

    /** The entity nearest the picture point Mouse while the game plays, through the game's camera */
    [[nodiscard]] static FEntity PickInPlay(const FViewportData& Data, class MEditor& Editor, FVector2 Mouse);
};
