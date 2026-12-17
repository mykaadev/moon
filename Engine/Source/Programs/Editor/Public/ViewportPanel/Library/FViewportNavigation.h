#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's navigation: what the mouse and the keys do to the view, and what moves it to a
// place: the views along the axes, the selection filling it, and bookmarks. It moves the view
// only and never changes the world. Positions on the picture are in UI pixels unless they say
// pixels
//
//     FViewportNavigation::Navigate(Data, Editor, Editor.GetShownWorld(), Input);
//     FViewportNavigation::FocusSelection(Data, Editor);
class FViewportNavigation final
{
public: // Functions
    FViewportNavigation() = delete;

    /**
     * Moves the view by what the mouse and the keys did in a frame. In perspective the right button looks around and
     * flies with W, A, S, D, Q and E, faster with Shift, and the wheel then sets the speed; Alt and the left button
     * orbit around the point under the mouse; the middle button pans; the wheel zooms. The orthographic views pan with
     * the right or middle button and zoom toward the mouse; Alt and the left button turn them into perspective, which
     * orbits, except the 2D plane, which pans. World is the world the view shows, whose meshes an orbit turns around
     */
    static void Navigate(FViewportData& Data, class MEditor& Editor, MWorld& World, const FViewportInput& Input);

    /**
     * The mouse and the keys of a frame over Canvas, a picture of the world. While the mouse is held its cursor stands
     * still, so the motion tells how far it moved
     */
    [[nodiscard]] static FViewportInput ReadInput(const class SUICanvas& Canvas, class MEditor& Editor);

    /** Holds the mouse in the next frame while the view's navigation wants it */
    static void HoldMouse(const FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    /**
     * True when the view's navigation should hold the mouse, hidden and in place: while flying, orbiting or panning in
     * perspective. Panning a flat view keeps the cursor, which follows the world under it
     */
    [[nodiscard]] static bool WantsMouseCapture(const FViewportData& Data, const FViewportInput& Input);

    /** Ends a flight or an orbit, and keeps a fly speed that the wheel changed in the user's settings */
    static void StopNavigating(FViewportData& Data, class MEditor& Editor);

    /** Makes flying faster or slower by Steps of the wheel, within its limits */
    static void ChangeFlySpeed(FViewportData& Data, float Steps);

    /** Makes the perspective view fly at Speed, in centimeters per second, and keeps it in the user's settings */
    static void SetFlySpeed(FViewportData& Data, class MEditor& Editor, float Speed);

    /** The fly speed the user keeps in the settings, within its limits, or Current when there is none */
    [[nodiscard]] static float ReadSavedFlySpeed(class MEditor& Editor, float Current);

    /** A fly speed brought within its limits */
    [[nodiscard]] static float ClampFlySpeed(float Speed);

    /**
     * How long one frame of the view's moves lasts, in seconds: the length of the latest frames, never more than a
     * thirtieth of a second; the fixed step in an automated run
     */
    [[nodiscard]] static float GetFrameSeconds(class MEditor& Editor);

    /**
     * Gives the open document its first look, once: a scene with meshes in perspective, through its game camera or
     * around its meshes; a prefab of sprites fitted with room around them; anything else its 2D plane. A fit waits for
     * the picture to have a size. Commands that move the view call it first, so what they set before the first frame
     * stays
     */
    static void TakeView(FViewportData& Data, class MEditor& Editor);

    /** Runs Look now when the picture has a size, or else keeps it as the waiting look */
    static void LookWhenSized(FViewportData& Data, TFunction<void()> Look);

    /** Runs the waiting look once the picture has a size; a focus whose meshes still load waits again */
    static void RunWaitingLook(FViewportData& Data);

    /** Looks at the scene's 2D plane: from the top for a top-down scene, from the front for a side view */
    static void SetPlaneView(FViewportData& Data, class MEditor& Editor);

    /**
     * Moves the view so the selected entities fill it: smoothly, or at once when bSmooth is false. Before the picture
     * has a size, or while the selection's meshes load, the focus waits for them
     */
    static void FocusSelection(FViewportData& Data, class MEditor& Editor, bool bSmooth = true);

    /** Moves the active pane's view to bookmark Slot of the active document, at once */
    static TResult<FCommandResult> GoToBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

    /**
     * Holds the navigation disc after a press on it, on the ball of view Ball or on its face. Letting go without a drag
     * looks along the ball's axis; a drag orbits in perspective
     */
    static void PressDisc(FViewportData& Data, TOptional<EEditorView> Ball);
    /**
     * Runs a frame of the held navigation disc: a drag past a few pixels turns the view into perspective and orbits it
     * around the middle of the picture, except on the 2D plane; letting go without a drag on a ball looks along its axis
     */
    static void DragDisc(FViewportData& Data, const FViewportInput& Input);
    /** Lets go of the navigation disc without picking a view, and ends its orbit */
    static void ReleaseDisc(FViewportData& Data);
    /** The balls of the navigation disc, the far ones first, each at its offset from the middle in units of the disc's reach */
    [[nodiscard]] static TArray<FNavigationBall> GetNavigation(const FViewportData& Data);

    /** The view's name, or "2D Plane", with its menu's arrow */
    [[nodiscard]] static FString GetViewLabel(const FViewportData& Data);

    /** The fly speed, such as "10.0 m/s", shown while flying so the wheel's change can be seen */
    [[nodiscard]] static FString GetFlySpeedLabel(const FViewportData& Data);

    /** The keys that move the active pane's view, as the tooltip of the view's name: they differ in perspective, along an axis and on the 2D plane */
    [[nodiscard]] static FStringView GetMoveKeys(const FViewportData& Data);

private: // Functions
    /**
     * Flies the perspective view while the right button is held: WASD, E and Q move it, Delta in pixels looks around,
     * the wheel's Wheel notches change the speed
     */
    static void Fly(FViewportData& Data, class MEditor& Editor, FVector2 Delta, float Wheel);
};
