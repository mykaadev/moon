#pragma once

#include "Application/Objects/MApplication.h"
#include "Application/Objects/MGame.h"
#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "Input/Types/InputTypes.h"
#include "Sandbox/SceneMenu/Types/SceneMenuTypes.h"

// The engine's test bench: a scene for each feature, with options to open and benchmark
class MSandboxGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;
    void OnFixedUpdate(MApplication& Application, float FixedDeltaTime) override;
    void OnUpdate(MApplication& Application, float DeltaTime) override;
    void OnRender(class MRenderer& Renderer) override;
    void OnDrawUI(const class WUICanvasWidget& Canvas, const TOptional<struct FCameraView>& View) override;
    void OnShutdown(MApplication& Application) override;
    //~ End MApplicationClient

private:
    /** Adds the project's actions, checks that the game's are there, and turns on the Game context */
    TResult<void> SetUpInput(MApplication& Application);

    /** Finds the scenes, opens the one -Open names, and opens the menu for -SceneMenu */
    void SetUpScenes(MApplication& Application);

    /** Replaces the world with the scene Index of the menu's scenes, and starts it */
    void OpenScene(MApplication& Application, int32 Index);

    /** Starts the world's scene: flies its camera, or shows the square when it has none */
    void StartScene(MApplication& Application);

    /** Starts measuring every scene for -BenchmarkScenes, each in a program of its own */
    void StartSceneBenchmarks(MApplication& Application);

    /** Draws the scene menu while it is open: a window with a row for each scene */
    void DrawSceneMenu();

    /** Loads the controls for a touch screen, which the game goes on without when they cannot load */
    void LoadTouchControls(MApplication& Application);

    /** Runs the commands whose turn came in the world's View Tours */
    void RunViewTours(MApplication& Application);

    /** Moves the square one fixed step by its Move action, inside the window */
    void MoveSquare(MApplication& Application, float FixedDeltaTime);

#if !ENGINE_BUILD_SHIPPING
    /** Shows the square state, for development */
    void DrawDebugPanel();
#endif

private: // Variables
    /** Speed of the square, in pixels per second */
    static constexpr float Speed = 500.0f;

    /** Size of the square, in pixels */
    static constexpr FVector2 SquareSize = FVector2(48.0f, 48.0f);

    /** Color of the screen behind the square */
    static constexpr FColor BackgroundColor = FColor(24, 26, 33);

    /** Color of the square */
    static constexpr FColor SquareColor = FColor(90, 170, 250);

    /** Color of the square after Space */
    static constexpr FColor AlternateColor = FColor(250, 170, 90);

    /** The id of the square's debug panel */
    static constexpr FName PanelId = FName("Sandbox.Square");

    /** The input context that is always on: Quit */
    static constexpr FStringView GameContext = "Game";

    /** The input context for the mouse with a free cursor, always on: Point, PointScroll */
    static constexpr FStringView PointerContext = "Pointer";

    /** The input context while the square shows: SquareMove, SquareColor */
    static constexpr FStringView SquareContext = "Square";

    /** The actions the game's .input file must have */
    static constexpr FStringView RequiredActions[] = {"Quit", "SquareMove", "SquareColor", "SceneMenu"};

    /** Leaves the game */
    FInputActionId QuitAction;

    /** Moves the square */
    FInputActionId MoveAction;

    /** Changes the square's color */
    FInputActionId ColorAction;

    /** Opens and closes the scene menu */
    FInputActionId SceneMenuAction;

    /** The test bench's scenes, by feature */
    TArray<FSandboxScene> Scenes;

    /** The open scene's index in Scenes; IndexNone when the open scene is not among them */
    int32 CurrentScene = IndexNone;

    /** True while the scene menu shows */
    bool bSceneMenuOpen = false;

    /** The scene the menu picked, opened on the next update; IndexNone when none waits */
    int32 PickedScene = IndexNone;

    /** The name tags over the copies of the scene's stress grids */
    TUniquePtr<class WSandboxNameTagsWidget> NameTags;

    /** The sticks and buttons for a player with a touch screen; null when they could not load */
    TUniquePtr<class MWidgetScreen> TouchControls;

    /** Shows what the talks of the scene say */
    TUniquePtr<class MSandboxTalker> Talker;

    /** The run of every scene's benchmark for -BenchmarkScenes; null otherwise */
    TUniquePtr<class MSceneBenchmarkRun> BenchmarkRun;

    /** The game time each scene of -BenchmarkScenes is measured for when it names none, in seconds */
    static constexpr int64 DefaultBenchmarkSeconds = 5;

    /** How long each frame waits while the scenes' programs run, in seconds */
    static constexpr double BenchmarkWaitSeconds = 0.05;

    /** True once a View Tour ran a command, so leaving the scene goes back to the lit view */
    bool bViewTourRan = false;

    /** True when the scene has a camera to fly, false in the square's mode */
    bool bSceneMode = false;

    /** Top-left corner of the square after the last fixed step, in pixels */
    FVector2 Position;

    /** Top-left corner of the square after the fixed step before the last, in pixels */
    FVector2 PreviousPosition;

    /** Progress toward the next fixed step, from 0 to 1, for drawing between steps */
    float FixedStepAlpha = 0.0f;

    /** True after Space, until Space is pressed again */
    bool bUseAlternateColor = false;
};
