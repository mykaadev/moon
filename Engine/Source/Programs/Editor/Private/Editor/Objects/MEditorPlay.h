#pragma once

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The game that plays in the editor, or a prefab that runs there without one, in a play world of its own
class MEditorPlay final
{
public: // Functions
    /** Nothing plays yet. Editor must outlive it */
    explicit MEditorPlay(class MEditor& InEditor);

    /** Checks that Stop ran */
    ~MEditorPlay();

    MEditorPlay(const MEditorPlay&) = delete;
    MEditorPlay& operator=(const MEditorPlay&) = delete;

    /** Starts the game that CreateGame makes in a new play world, its player at Place if that is set; bSimulate runs it without the game's controls */
    void Start(bool bSimulate = false, TOptional<FVector> Place = {});

    /** Runs the active prefab's copy in the play world, with no game */
    void SimulatePrefab();

    /** Ends the game or the prefab's simulation and throws the play world away */
    void Stop();

    /** Tells the game, if one plays, that the editor goes away or is back */
    void TellAway(bool bAway);

    /** Pauses the game, or lets it run again */
    void TogglePause();

    /** Leaves the game's camera and mutes its controls, or takes them back */
    void SetEjected(bool bInEjected);

    /** Sets the game's time scale for this run of the editor */
    void SetTimeScale(float Scale);

    /** Game time for each second of real time, the setting p.TimeScale */
    [[nodiscard]] float GetTimeScale() const;

    /** True while the play world shows, for the game or a prefab's simulation, paused or not */
    [[nodiscard]] bool IsPlaying() const { return Game.IsValid() || bSimulatingPrefab; }

    /** True while a prefab's copy runs in the play world */
    [[nodiscard]] bool IsSimulatingPrefab() const { return bSimulatingPrefab; }

    /** True while the game is paused */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** True while the game plays and the view has left the game's camera */
    [[nodiscard]] bool IsEjected() const { return Game.IsValid() && bEjected; }

    /** True while the viewport shows the game through its own camera, with its controls */
    [[nodiscard]] bool IsViewingGame() const { return Game.IsValid() && !bEjected; }

    /** True while the debug drawing is what was chosen for the running game's view, which lasts until it stops */
    [[nodiscard]] bool IsGameDebug() const { return bGameDebug; }

    /** The game while it plays, or null */
    [[nodiscard]] class MGame* GetGame() const { return Game.Get(); }

    /** Registers the commands that start, steer and end it */
    void RegisterCommands(MCommandRegistry& Commands);

private: // Functions
    /** Fills the play world, made fresh, with copies of the objects of World */
    void CopyIntoPlayWorld(class MWorld& World);

    /** Throws the play world away and gives the keys and the mouse back */
    void DropPlayWorld();

    /** Gives the game's view its own debug drawing, with nothing on at first, and the editor's view its own back */
    void SwapDebugDrawing();

    /** Registers Play, Free the View, the mouse and the game speed */
    void RegisterStartCommands(MCommandRegistry& Commands);

    /** Registers pause, step, stop and the prefab simulation */
    void RegisterRunCommands(MCommandRegistry& Commands);

    /** Plays the game as simulate and here of Arguments say, for play.start */
    TResult<FCommandResult> RunPlay(const FCommandArguments& Arguments);

    /** Leaves the game's camera or takes it back, for play.eject */
    TResult<FCommandResult> RunEject();

    /** Sets the time scale to scale of Arguments, from 0 to 10, for play.timeScale */
    TResult<FCommandResult> RunTimeScale(const FCommandArguments& Arguments);

    /** Pauses the game or lets it run again, for play.pause */
    TResult<FCommandResult> RunPause(const FCommandArguments& Arguments);

    /** Runs a copy of the open prefab, for prefab.simulate */
    TResult<FCommandResult> RunSimulatePrefab();

    /** Runs as many fixed steps of the paused game as frames of Arguments says, for play.step */
    TResult<FCommandResult> RunStep(const FCommandArguments& Arguments);

private: // Variables
    /** The log category of the editor */
    static constexpr FLogCategory LogEditor = FLogCategory("Editor");

    /** The editor whose scene it plays */
    class MEditor& Editor;

    /** The game while it plays */
    TUniquePtr<class MGame> Game;

    /** True while the play world is paused */
    bool bPaused = false;

    /** True while a prefab's copy runs in the play world */
    bool bSimulatingPrefab = false;

    /** True while the view has left the game's camera */
    bool bEjected = false;

    /** True while the debug drawing shows what was chosen for the game's own view, not for the editor's */
    bool bGameDebug = false;

    /** The debug drawing of the view that does not show now: the names that are on, joined by commas, and the view mode */
    FString OtherDebugShown;
    FString OtherDebugMode;
};
