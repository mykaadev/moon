#pragma once

#include "Application/ApplicationClient.h"
#include "Commands.h"
#include "CoreMinimal.h"
#include "GameProgram.h"
#include "World/World.h"

// The editor of a project. While stopped, it shows and edits its own world, which starts
// empty until levels can fill it. Play runs the game in the application's world, inside the
// viewport; Stop throws that world away. The panels always work on the shown world.
//
// Every change to the edit world is a command, run through the command registry from the
// menus, the keys, the panels, the command palette and the console, and lands in the undo
// history. Changes to the play world are not kept: Stop throws them away
//
// Owner of:   the edit world, its undo history, the commands, the game while it plays, the selection, the toolbar, the panels and the command palette
// Writes:     Play, TogglePause, Step, Stop, Select, RunCommand, AddEntity, DestroySelection, OpenCommandPalette
// Reads:      GetShownWorld, GetSelection, IsPlaying, IsPaused, GetGame, GetCommands, GetTransactions, GetProjectName, GetApplication
// Events:     none
// Uses:       the application, whose world is the play world; the game's CreateGame
// Saved:      nothing yet; levels will save the edit world
class MEditor final : public MApplicationClient
{
public: // Functions
    /** An editor for the project ProjectName, which plays the game that InCreateGame makes */
    MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame);

    /** Checks that OnShutdown ran */
    ~MEditor() override;

    MEditor(const MEditor&) = delete;
    MEditor& operator=(const MEditor&) = delete;

    //~ Begin MApplicationClient
    void OnStart(class MApplication& InApplication) override;
    void OnFixedUpdate(class MApplication& InApplication, float FixedDeltaTime) override;
    void OnUpdate(class MApplication& InApplication, float DeltaTime) override;
    void OnRender(class MRenderer& Renderer) override;
    void OnShutdown(class MApplication& InApplication) override;
    //~ End MApplicationClient

    /** Starts the game in a new play world */
    void Play();

    /** Pauses the game, or lets it run again */
    void TogglePause();

    /** While paused, runs the game for one fixed step */
    void Step();

    /** Ends the game and throws its world away; the edit world shows again */
    void Stop();

    /** True while the game plays, paused or not */
    [[nodiscard]] bool IsPlaying() const { return Game.IsValid(); }

    /** True while the game is paused */
    [[nodiscard]] bool IsPaused() const { return bPaused; }

    /** The game while it plays, or null */
    [[nodiscard]] class MGame* GetGame() const { return Game.Get(); }

    /** The world the panels show: the play world while playing, the edit world otherwise */
    [[nodiscard]] MWorld& GetShownWorld();

    /** The selected entity, or an invalid handle once it is gone */
    [[nodiscard]] FEntity GetSelection() const { return Selection.IsValid() ? Selection : FEntity(); }

    /** Selects Entity, or nothing when it is invalid */
    void Select(FEntity Entity) { Selection = Entity; }

    /** Runs the command Id for a person, from a menu, a key or a panel. A failure goes to the log and to a notice. The result, or nothing after a failure */
    TOptional<FCommandResult> RunCommand(FStringView Id, const FCommandArguments& Arguments = {});

    /** The commands */
    [[nodiscard]] MCommands& GetCommands() const { return *Commands; }

    /** The edit world's undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return *Transactions; }

    /** Adds an entity with a transform to the shown world at Location, and selects it: with entity.create while editing, at once while playing */
    FEntity AddEntity(const FVector& Location);

    /** The world point at the middle of the viewport, where new entities go */
    [[nodiscard]] FVector GetViewCenter() const;

    /** Destroys the selected entity and its children: with entity.delete while editing, at once while playing */
    void DestroySelection();

    /** Opens the command palette */
    void OpenCommandPalette();

    /** The name of the project */
    [[nodiscard]] const FString& GetProjectName() const { return ProjectName; }

    /** The application; valid from OnStart to OnShutdown */
    [[nodiscard]] class MApplication& GetApplication() const;

private: // Functions
    /** Registers the editor's commands, and each command in the console */
    void RegisterCommands();

    /** Runs the commands whose shortcuts were pressed. While the game has the keyboard, only the play controls listen */
    void RunShortcuts();

private: // Variables
    /** The name of the project */
    FString ProjectName;

    /** Makes the game when Play starts */
    FCreateGameFunction CreateGame = nullptr;

    /** The application, from OnStart to OnShutdown */
    class MApplication* Application = nullptr;

    /** The world the editor edits while stopped */
    TUniquePtr<MWorld> EditWorld;

    /** The edit world's undo history */
    TUniquePtr<MTransactions> Transactions;

    /** The commands */
    TUniquePtr<MCommands> Commands;

    /** The ids of the console commands that run registered commands */
    TArray<FString> ConsoleCommands;

    /** The game while it plays */
    TUniquePtr<class MGame> Game;

    /** True while the game is paused */
    bool bPaused = false;

    /** The selected entity */
    FEntity Selection;

    /** The menu bar with the play controls */
    TUniquePtr<class SEditorToolbar> Toolbar;

    /** The Viewport panel */
    TUniquePtr<class SViewportPanel> Viewport;

    /** The Outliner panel */
    TUniquePtr<class SOutlinerPanel> Outliner;

    /** The Details panel */
    TUniquePtr<class SDetailsPanel> Details;

    /** The Content Browser panel */
    TUniquePtr<class SContentBrowserPanel> ContentBrowser;

    /** The History panel */
    TUniquePtr<class SHistoryPanel> History;

    /** The command palette */
    TUniquePtr<class SCommandPalette> Palette;
};
