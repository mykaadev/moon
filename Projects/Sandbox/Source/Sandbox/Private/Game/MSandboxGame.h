#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"
#include "SceneMenu/SceneMenuTypes.h"

// The engine's test bench: a scene for each feature, in the feature's folder. Tab opens the scene
// menu, which opens another scene; -Open=Shadows/CutoutShadow starts in one and -SceneMenu starts
// with the menu open. -BenchmarkScenes=Seconds measures every scene, or those whose path holds the
// text of -Only, and writes one report under Saved/Benchmarks; -Compare=Folder adds each scene's
// change from the earlier report in Folder. A scene with a camera is flown through by the
// camera's Free Camera. Without one, it moves a square with the arrow keys, WASD or the left
// stick, and Space changes its color. F1 shows the debug panel, Escape quits.
// A scene's Stress Grid fills it with thousands of meshes, its camera's Camera Path flies the
// camera only while a benchmark measures the scene, and its View Tour switches debug views.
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
    void OnRender(class MRenderer& Renderer) override;
    void OnDrawUI(class SUIPainter& Painter, const TOptional<struct FCameraView>& View) override;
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

    /** Opens and closes the scene menu, moves its focus, and opens the scene it picked */
    void UpdateSceneMenu(MApplication& Application);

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
    static constexpr FVector2 SquareSize{48.0f, 48.0f};

    /** Color of the screen behind the square */
    static constexpr FColor BackgroundColor{24, 26, 33};

    /** Color of the square */
    static constexpr FColor SquareColor{90, 170, 250};

    /** Color of the square after Space */
    static constexpr FColor AlternateColor{250, 170, 90};

    /** Asset id of the project's Sandbox.input file, which holds the free camera's controls */
    static constexpr FStringView InputActionsId = "78e5ee1a-773c-4ab5-8c25-a4060863ca0b";

    /** The id of the square's debug panel */
    static constexpr FStringView PanelId = "Sandbox.Square";

    /** The input context that is always on: Quit */
    static constexpr FStringView GameContext = "Game";

    /** The input context while the square shows: SquareMove, SquareColor */
    static constexpr FStringView SquareContext = "Square";

    /** The input context while the scene menu shows: SceneMenuOpen, SceneMenuUp, SceneMenuDown */
    static constexpr FStringView SceneMenuContext = "SceneMenu";

    /** The actions the game's .input file must have */
    static constexpr FStringView RequiredActions[] = {
        "Quit", "SquareMove", "SquareColor", "SceneMenu", "SceneMenuOpen", "SceneMenuUp", "SceneMenuDown"};

    /** Leaves the game */
    FInputActionId QuitAction;

    /** Moves the square */
    FInputActionId MoveAction;

    /** Changes the square's color */
    FInputActionId ColorAction;

    /** Opens and closes the scene menu */
    FInputActionId SceneMenuAction;

    /** Opens the scene menu's focused scene */
    FInputActionId SceneMenuOpenAction;

    /** Focuses the scene above in the menu */
    FInputActionId SceneMenuUpAction;

    /** Focuses the scene below in the menu */
    FInputActionId SceneMenuDownAction;

    /** The test bench's scenes, by feature */
    TArray<FSandboxScene> Scenes;

    /** The open scene's index in Scenes; IndexNone when the open scene is not among them */
    int32 CurrentScene = IndexNone;

    /** The scene menu */
    TUniquePtr<class SSandboxSceneMenu> SceneMenu;

    /** The name tags over the copies of the scene's stress grids */
    TUniquePtr<class SSandboxNameTags> NameTags;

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
