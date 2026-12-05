#pragma once

#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Rendering/FCameraView.h"
#include "Setup/Data/FOutpostGameSettings.h"
#include "World/MEntity.h"

// Outpost: drive a six-wheeled rover around a lunar base at dawn and push the cargo crates into
// the hangar bay. The project's game settings name everything else; this class sets the scene
// up for driving, switches between the chase camera
// and photo mode, and draws the HUD
//
// Command-line options:
//   -Autopilot   the rover drives its route by itself, for automated runs (not in Shipping builds)
//   -Crates=N    drops N more crates beside the base, as a stress test of the physics
//   -Benchmark   the engine's benchmark: the rover drives its route, lap after lap
class MOutpostGame final : public MGame
{
public: // Functions
    /** Registers the game's components with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Constructor */
    MOutpostGame();

    /** Destructor */
    ~MOutpostGame() override;

    MOutpostGame(const MOutpostGame&) = delete;
    MOutpostGame& operator=(const MOutpostGame&) = delete;

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;

    void OnFixedUpdate(class MApplication& Application, float FixedDeltaTime) override;

    void OnUpdate(class MApplication& Application, float DeltaTime) override;

    void OnDrawUI(class SUIPainter& Painter) override;

    void OnShutdown(class MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** Gives the rock scatter the total count from -Rocks=N on the command line, when it is given */
    void ReadRockCount(class MApplication& Application);

    /** Reads the settings, the actions and the HUD, and turns the scene into a place to drive */
    TResult<void> SetUp(class MApplication& Application);

    /** Adds the player's actions, checks that the game's are there, and turns on driving */
    TResult<void> SetUpInput(class MApplication& Application);

    /** Starts the autopilot on the scene's route, for -Autopilot and -Benchmark */
    void StartAutopilot();

    /** Switches between the chase camera with the player driving, and photo mode with the camera flying */
    void TogglePhotoMode(class MInput& Input);

    /** What the HUD shows this frame, as seen through the view camera on a picture of PictureSize points */
    [[nodiscard]] struct FOutpostHudState MakeHudState(FVector2 PictureSize) const;

    /** The view through the world's view camera */
    [[nodiscard]] FCameraView MakeView() const;

#if !ENGINE_BUILD_SHIPPING
    /** Shows the rover and the delivery job, for development */
    void DrawDebugPanel() const;
#endif

private: // Variables
    /** The project's game settings */
    FOutpostGameSettings Settings;

    /** The HUD, once it loaded */
    TUniquePtr<class SOutpostHud> Hud;

    /** The application's world, where the game lives */
    class MWorld* GameWorld = nullptr;

    /** The player's input */
    class MInput* PlayerInput = nullptr;

    /** The delivery job, on the world */
    class MCargoDelivery* Delivery = nullptr;

    /** The rover and its controller */
    MEntity Rover{};
    class MRoverController* Controller = nullptr;

    /** The rover's autopilot, or null while the player drives */
    class MRoverAutopilot* Autopilot = nullptr;

    /** The camera's two ways of moving */
    class MChaseCamera* Chase = nullptr;
    class MPhotoMode* Photo = nullptr;

    /** Where the rover started, where a fall out of the world puts it back */
    FTransform Start{};

    /** The input context that is always on: Quit, PhotoMode, Reset */
    static constexpr FStringView GameContext = "Game";

    /** The input context while the player drives */
    static constexpr FStringView DriveContext = "Drive";

    /** The input context while photo mode flies the camera */
    static constexpr FStringView PhotoContext = "Photo";

    /** The always-on actions */
    FInputActionId QuitAction;
    FInputActionId PhotoModeAction;
    FInputActionId ResetAction;

    /** The debug drawing category of the autopilot's route */
    static constexpr FStringView RouteCategory = "outpost.route";

    /** The height below which the rover counts as fallen out of the world, in centimeters */
    static constexpr float FallLimit = -10000.0f;

    /** Seconds since the game started, for the hints */
    float RunTime = 0.0f;

    /** True once the game is set up and plays */
    bool bReady = false;

    /** True while photo mode flies the camera */
    bool bPhotoMode = false;

    /** The engine's benchmark when the run is one, or null */
    class MBenchmark* Benchmark = nullptr;
};
