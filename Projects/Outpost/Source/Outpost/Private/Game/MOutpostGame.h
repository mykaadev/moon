#pragma once

#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "Rendering/FCameraView.h"
#include "Setup/Data/FOutpostGameSettings.h"
#include "Strings/FName.h"
#include "World/MEntity.h"

// Outpost: drive a six-wheeled rover around a lunar base at dawn and push the cargo crates into
// the hangar bay. The project's game settings name everything else; this class sets the scene
// up for driving, switches between the chase camera and photo mode, where the camera's Free
// Camera flies it, and draws the HUD
//
// Command-line options:
//   -Autopilot   the rover drives its route by itself, for automated runs (not in Shipping builds)
//   -Crates=N    drops N more crates beside the base, as a stress test of the physics
//   -Benchmark   the engine's benchmark: the rover drives its route, lap after lap
class MOutpostGame final : public MGame
{
public: // Functions
    /** Constructor */
    MOutpostGame();

    /** Destructor */
    ~MOutpostGame() override;

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;

    void OnFixedUpdate(class MApplication& Application, float FixedDeltaTime) override;

    void OnUpdate(class MApplication& Application, float DeltaTime) override;

    void OnDrawUI(const class SUICanvas& Canvas, const TOptional<FCameraView>& View) override;

    void OnShutdown(class MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** Reads the settings, the actions and the HUD, and turns the scene into a place to drive */
    TResult<void> SetUp(class MApplication& Application);

    /** Adds the player's actions, checks that the game's are there, and turns on driving */
    TResult<void> SetUpInput(class MApplication& Application);

    /** Places the rover at the play start or the scene's player start, and finds its controller */
    TResult<void> PlaceRover(class MApplication& Application);

    /** Drops the crates of -Crates=N beside the base. Returns how many it dropped */
    TResult<int32> DropCrates(class MApplication& Application);

    /** Places the chase camera, following the rover, with its free camera off */
    TResult<void> PlaceCamera(class MApplication& Application);

    /** Starts the autopilot on the scene's route for -Autopilot and -Benchmark, and notes the run on the benchmark */
    void SetUpAutopilot(class MApplication& Application, int32 CrateCount);

    /** Switches between the chase camera with the player driving, and photo mode with the camera flying */
    void TogglePhotoMode(class MInput& Input);

    /** What the HUD shows this frame, as seen through View on a picture of PictureSize points */
    [[nodiscard]] struct FOutpostHudState MakeHudState(const TOptional<FCameraView>& View, FVector2 PictureSize) const;

    /** Sets State's bearing, distance and place on the picture of the delivery bay nearest to Location */
    void AddNearestBay(struct FOutpostHudState& State, const FVector& Location, const TOptional<FCameraView>& View,
        FVector2 PictureSize) const;

    /** The bearing of To seen from From, in degrees from +X toward +Y */
    [[nodiscard]] static float GetBearing(const FVector& From, const FVector& To);

#if !ENGINE_BUILD_SHIPPING
    /** Adds the Outpost panel and the autopilot route's debug drawing category */
    void RegisterDebugTools(class MApplication& Application);

    /** Draws the autopilot's route when its debug category is on */
    void DrawRoute() const;

    /** Shows the rover and the delivery job, for development */
    void DrawDebugPanel() const;
#endif

private: // Variables
    /** The input context that is always on: Quit, PhotoMode, Reset */
    static constexpr FStringView GameContext = "Game";

    /** The input context while the player drives */
    static constexpr FStringView DriveContext = "Drive";

    /** The actions the game's .input file must have */
    static constexpr FStringView RequiredActions[] = {"Quit", "PhotoMode", "Reset", "Throttle", "Steer", "Handbrake"};

    /** The name of the debug panel */
    static constexpr FName PanelId{"Outpost.Rover"};

    /** The debug drawing category of the autopilot's route */
    static constexpr FStringView RouteCategory = "outpost.route";

    /** Meters in a centimeter */
    static constexpr float MetersPerCentimeter = 0.01f;

    /** Kilometers per hour in a centimeter per second */
    static constexpr float KilometersPerHourPerCentimeterPerSecond = 0.036f;

    /** The height below which the rover counts as fallen out of the world, in centimeters */
    static constexpr float FallLimit = -10000.0f;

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

    /** The rover */
    MEntity Rover{};

    /** The rover's controller */
    class MRoverController* Controller = nullptr;

    /** The rover's autopilot, or null while the player drives */
    class MRoverAutopilot* Autopilot = nullptr;

    /** The camera's behavior that chases the rover */
    class MChaseCamera* Chase = nullptr;

    /** The camera's behavior that flies it free in photo mode */
    class MFreeCamera* FreeCamera = nullptr;

    /** Where the rover started, where a fall out of the world puts it back */
    FTransform Start{};

    /** The action that quits the game */
    FInputActionId QuitAction;

    /** The action that turns photo mode on and off */
    FInputActionId PhotoModeAction;

    /** The action that puts the rover back on its wheels */
    FInputActionId ResetAction;

    /** Seconds since the game started, for the hints */
    float RunTime = 0.0f;

    /** True once the game is set up and plays */
    bool bReady = false;

    /** True while photo mode flies the camera */
    bool bPhotoMode = false;
};
