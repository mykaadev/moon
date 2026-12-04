#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/MInput.h"
#include "Rendering/MRenderer.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"
#include "World/MEntity.h"

// The sample game. With a scene that has a camera, as the light reference scene does, it flies
// that camera: WASD moves, Q and E go down and up, the arrow keys look around, Shift goes
// faster. Without one, it moves a square with the arrow keys or WASD, and Space changes its
// color. F1 shows the debug panel, Escape quits.
//
// Movement runs in fixed steps; drawing blends the last two steps, so motion stays smooth
// at each frame rate
class MSandboxGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;

    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override;

    void OnUpdate(MApplication& Application, float DeltaTime) override;

    void OnRender(MRenderer& Renderer) override;

    void OnShutdown(MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** Moves and turns the scene's camera from the keys held, over DeltaTime seconds */
    void FlyCamera(const MInput& Input, float DeltaTime);

    /** Runs the exposure command: "auto" for automatic exposure, or an exposure value for a fixed one */
    void SetExposure(class MConsole& Console, TArrayView<const FString> Arguments);

#if !ENGINE_BUILD_SHIPPING
    /** Shows the square state, for development */
    void DrawDebugPanel();
#endif

private: // Variables
    /** Speed of the square, in pixels per second */
    static constexpr float Speed = 500.0f;

    /** Speed of the camera, in centimeters per second, and how much faster Shift makes it */
    static constexpr float CameraSpeed = 600.0f;
    static constexpr float FastCameraFactor = 20.0f;

    /** How fast the arrow keys turn the camera, in degrees per second */
    static constexpr float TurnSpeed = 70.0f;

    /** Size of the square, in pixels */
    static constexpr FVector2 SquareSize{48.0f, 48.0f};

    /** Color of the screen behind the square */
    static constexpr FColor BackgroundColor{24, 26, 33};

    /** Color of the square */
    static constexpr FColor SquareColor{90, 170, 250};

    /** Color of the square after Space */
    static constexpr FColor AlternateColor{250, 170, 90};

    /** The console command that sets the camera's exposure */
    static constexpr FStringView ExposureCommand = "exposure";

    /** The scene's camera that the keys fly; invalid in the square's mode */
    MEntity Camera;

    /** Where the flown camera looks, in degrees */
    float CameraPitch = 0.0f;
    float CameraYaw = 0.0f;

    /** Top-left corner of the square after the last fixed step, in pixels */
    FVector2 Position;

    /** Top-left corner of the square after the fixed step before the last, in pixels */
    FVector2 PreviousPosition;

    /** Progress toward the next fixed step, from 0 to 1, for drawing between steps */
    float FixedStepAlpha = 0.0f;

    /** True after Space, until Space is pressed again */
    bool bUseAlternateColor = false;

    /** The console the exposure command is registered with */
    class MConsole* Console = nullptr;
};
