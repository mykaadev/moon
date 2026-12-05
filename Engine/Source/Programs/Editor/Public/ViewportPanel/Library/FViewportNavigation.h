#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's navigation: what the mouse and the keys do to the view, and what moves it to a
// place: the views along the axes, the selection filling it, bookmarks, and looking through a
// camera entity. It moves the view only and never changes the world. Positions on the picture
// are in UI pixels unless they say pixels
//
//     FViewportNavigation::Navigate(Data, Editor, Input);
//     FViewportNavigation::FocusSelection(Data, Editor);
class FViewportNavigation final
{
public: // Functions
    FViewportNavigation() = delete;

    /** Moves the view by what the mouse and the keys did in a frame, not while the game's camera shows. In perspective the right button looks around and flies with W, A, S, D, Q and E, faster with Shift, and the wheel then sets the speed; Alt and the left button orbit around the point under the mouse; the middle button pans; the wheel zooms. The orthographic views pan with the right or middle button and zoom toward the mouse */
    static void Navigate(FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    /** Ends a flight or an orbit, and keeps a fly speed that the wheel changed in the user's settings */
    static void StopNavigating(FViewportData& Data, class MEditor& Editor);

    /** Makes flying faster or slower by Steps of the wheel, within its limits */
    static void ChangeFlySpeed(FViewportData& Data, float Steps);

    /** A fly speed brought within its limits */
    [[nodiscard]] static float ClampFlySpeed(float Speed);

    /** How long one frame of the view's moves lasts, in seconds: the length of the latest frames, never more than a thirtieth of a second */
    [[nodiscard]] static float GetFrameSeconds(class MEditor& Editor);

    /** Gives the open document its first look, once: a scene with meshes in perspective, through its game camera or around its meshes; a prefab of sprites fitted with room around them; anything else its 2D plane. A fit waits for the picture to have a size. Commands that move the view call it first, so what they set before the first frame stays */
    static void TakeView(FViewportData& Data, class MEditor& Editor);

    /** Runs Look now when the picture has a size, or else keeps it as the waiting look */
    static void LookWhenSized(FViewportData& Data, TFunction<void()> Look);

    /** Runs the waiting look once the picture has a size; a focus whose meshes still load waits again */
    static void RunWaitingLook(FViewportData& Data);

    /** Looks at the scene's 2D plane: from the top for a top-down scene, from the front for a side view */
    static void SetPlaneView(FViewportData& Data, class MEditor& Editor);

    /** Moves the view so the selected entities fill it: smoothly, or at once when bSmooth is false. Before the picture has a size, or while the selection's meshes load, the focus waits for them */
    static void FocusSelection(FViewportData& Data, class MEditor& Editor, bool bSmooth = true);

    /** Moves the active pane's view to bookmark Slot of the active document, at once */
    static TResult<FCommandResult> GoToBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

    /** Looks through the camera entity Camera: a perspective camera from its eye with its field of view, any other down the 2D plane with its size on the picture's shorter side. Moving the view then moves the camera */
    static void Pilot(FViewportData& Data, class MEditor& Editor, MEntity Camera);

    /** Stops piloting; the camera stays where the view left it, and the view gets its own field of view back */
    static void StopPiloting(FViewportData& Data);

    /** The balls of the navigation gizmo, the far ones first, each at its offset from the middle in units of the gizmo's reach */
    [[nodiscard]] static TArray<FNavigationBall> GetNavigation(const FViewportData& Data);

    /** The view's name with its menu's arrow */
    [[nodiscard]] static FString GetViewLabel(const FViewportData& Data);

    /** How to move in the view; while flying, the speed */
    [[nodiscard]] static FString GetMoveHint(const FViewportData& Data);
};
