#pragma once

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"

// The viewport's navigation: what the mouse and keys do to the view
class LViewportNavigationLibrary final
{
public: // Functions
    LViewportNavigationLibrary() = delete;

    /** Moves the view by what the mouse and keys did in a frame */
    static void Navigate(FViewportData& Data, class MEditor& Editor, MWorld& World, const FViewportInput& Input);

    /** The mouse and keys of a frame over Canvas; a held mouse's cursor stands still */
    [[nodiscard]] static FViewportInput ReadInput(const class WUICanvasWidget& Canvas, class MEditor& Editor);

    /** Holds the mouse in the next frame while the view's navigation wants it */
    static void HoldMouse(const FViewportData& Data, class MEditor& Editor, const FViewportInput& Input);

    /** True when navigation should hold the mouse, hidden and in place */
    [[nodiscard]] static bool WantsMouseCapture(const FViewportData& Data, const FViewportInput& Input);

    /** Ends a flight or an orbit, and keeps a fly speed that the wheel changed in the user's settings */
    static void StopNavigating(FViewportData& Data, class MEditor& Editor);

    /** Makes flying faster or slower by Steps of the wheel, within its limits */
    static void ChangeFlySpeed(FViewportData& Data, float Steps);

    /** Makes the perspective view fly at Speed and keeps it in the user's settings */
    static void SetFlySpeed(FViewportData& Data, class MEditor& Editor, float Speed);

    /** The fly speed the user keeps in the settings, within its limits */
    [[nodiscard]] static float ReadSavedFlySpeed(class MEditor& Editor);

    /** A fly speed brought within its limits */
    [[nodiscard]] static float ClampFlySpeed(float Speed);

    /** How long one frame of the view's moves lasts, in seconds, at most a thirtieth of a second */
    [[nodiscard]] static float GetFrameSeconds(class MEditor& Editor);

    /** Gives the open document its first look, once; a fit waits for the picture to have a size */
    static void TakeView(FViewportData& Data, class MEditor& Editor);

    /** Runs Look now when the picture has a size, or else keeps it as the waiting look */
    static void LookWhenSized(FViewportData& Data, TFunction<void()> Look);

    /** Runs the waiting look once the picture has a size; a focus whose meshes still load waits again */
    static void RunWaitingLook(FViewportData& Data);

    /** Looks at the scene's 2D plane: from the top or from the front */
    static void SetPlaneView(FViewportData& Data, class MEditor& Editor);

    /** Moves the view so the selection fills it, smoothly unless bSmooth is false */
    static void FocusSelection(FViewportData& Data, class MEditor& Editor, bool bSmooth = true);

    /** Moves the active pane's view to bookmark Slot of the active document, at once */
    static TResult<FCommandResult> GoToBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

    /** Holds the navigation disc after a press on it, on the ball Ball or its face */
    static void PressDisc(FViewportData& Data, TOptional<EEditorView> Ball);
    /** Runs a frame of the held navigation disc: a drag orbits the view */
    static void DragDisc(FViewportData& Data, const FViewportInput& Input);
    /** Lets go of the navigation disc without picking a view, and ends its orbit */
    static void ReleaseDisc(FViewportData& Data);
    /** The balls of the navigation disc, far ones first, at their offsets */
    [[nodiscard]] static TArray<FNavigationBall> GetNavigation(const FViewportData& Data);

    /** The view's name, or "2D Plane", with its menu's arrow */
    [[nodiscard]] static FString GetViewLabel(const FViewportData& Data);

    /** The fly speed, such as "10.0 m/s", shown while flying so the wheel's change can be seen */
    [[nodiscard]] static FString GetFlySpeedLabel(const FViewportData& Data);

    /** The keys that move the active pane's view, as the view name's tooltip */
    [[nodiscard]] static FStringView GetMoveKeys(const FViewportData& Data);

private: // Functions
    /** Flies the perspective view while the right button is held; Wheel changes speed */
    static void Fly(FViewportData& Data, class MEditor& Editor, FVector2 Delta, float Wheel);
};
