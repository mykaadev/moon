#include "Editor/Objects/MEditorPlay.h"

#include "Application/Objects/MApplication.h"
#include "Application/Objects/MGame.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Autosave/Tools/MAutosaveTool.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "UI/Objects/MUIContext.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

MEditorPlay::MEditorPlay(MEditor& InEditor) : Editor(InEditor)
{
}

MEditorPlay::~MEditorPlay()
{
    ENGINE_CHECKF(!Game.IsValid(), "MEditorPlay::Stop did not run before the editor was destroyed.");
}

void MEditorPlay::Start(bool bSimulate, TOptional<FVector> Place)
{
    if (Game.IsValid())
    {
        return;
    }

    // A game that crashes takes the editor with it
    Editor.GetTool<MAutosaveTool>().CopyBefore();

    // The game plays the scene, so the scene's tab shows
    Editor.ActivateDocument(0);
    Editor.KeepSelection();

    // The play world starts as a copy of the edit world, as a saved scene would load
    CopyIntoPlayWorld(Editor.GetTransactions().GetWorld());
    Editor.GetApplication().SetPlayStart(Place);
    Game = Editor.MakeGame();
    ENGINE_CHECKF(Game.IsValid(), "The function that creates the game returned nothing for the project '{}'.", Editor.GetProjectName());
    LLogLibrary::Info(LogEditor, "{} {}.", bSimulate ? "Simulating" : "Playing", Editor.GetProjectTitle());
    Game->OnStart(Editor.GetApplication());
    SetEjected(bSimulate);
    Editor.ShowKeptSelection();
}

void MEditorPlay::SimulatePrefab()
{
    if (IsPlaying() || Editor.GetActiveDocument() <= 0)
    {
        return;
    }
    Editor.EndDrag(true);
    Editor.KeepSelection();
    CopyIntoPlayWorld(Editor.GetTransactions().GetWorld());
    bSimulatingPrefab = true;
    SetEjected(false);
    Editor.ShowKeptSelection();
    LLogLibrary::Info(LogEditor, "Simulating {}.", Editor.GetActiveFile().GetName());
}

void MEditorPlay::CopyIntoPlayWorld(MWorld& World)
{
    MApplication& Application = Editor.GetApplication();
    Application.ResetWorld();
    Application.SetWorldRunning(true);
    Application.AddProjectInputActions();
    bPaused = false;
    TArray<FString> Objects;
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(World))
    {
        Objects.Add(LSceneLibrary::WriteObject(Entity, Application.GetComponentTypes(), &Application.GetSubsystem<SPrefabLibrarySubsystem>()));
    }
    if (const TResult<TArray<FEntity>> Copied = LSceneLibrary::ReadObjects(
            Application.GetWorld(), Application.GetComponentTypes(), Objects, &Application.GetSubsystem<SPrefabLibrarySubsystem>());
        Copied.IsError())
    {
        LLogLibrary::Error(LogEditor, "The objects cannot be copied into the play world: {}", Copied.GetError().Message);
    }
    Application.ApplySceneBackground();

    // The keys go to the game at once, whichever panel had them
    Application.GetUI().FocusPanel(FEditorPanels::Viewport);
}

void MEditorPlay::Stop()
{
    if (bSimulatingPrefab)
    {
        DropPlayWorld();
        bSimulatingPrefab = false;
        SetEjected(false);
        Editor.ShowKeptSelection();
        LLogLibrary::Info(LogEditor, "Stopped the simulation; its world is gone.");
        return;
    }
    if (!Game.IsValid())
    {
        return;
    }

    // The game ends first, then its world, so behaviors still have the game
    Game->OnShutdown(Editor.GetApplication());
    DropPlayWorld();
    Game.Reset();
    SetEjected(false);

    // The next game starts with nothing on again
    OtherDebugShown = FString();
    OtherDebugMode = FString();
    Editor.GetApplication().SetPlayStart({});
    Editor.ShowKeptSelection();
    LLogLibrary::Info(LogEditor, "Stopped {}; the play world is gone.", Editor.GetProjectTitle());
}

void MEditorPlay::DropPlayWorld()
{
    MApplication& Application = Editor.GetApplication();
    Application.ResetWorld();
    Application.GetSubsystem<SInputSubsystem>().ClearActions();
    Application.GetSubsystem<SInputSubsystem>().SetMouseFreed(false);
    Application.SetWorldRunning(true);
    bPaused = false;
}

void MEditorPlay::TellAway(bool bAway)
{
    if (Game.IsValid())
    {
        Game->OnAway(Editor.GetApplication(), bAway);
    }
}

void MEditorPlay::TogglePause()
{
    if (!IsPlaying())
    {
        return;
    }
    bPaused = !bPaused;
    Editor.GetApplication().SetWorldRunning(!bPaused);
}

void MEditorPlay::SetEjected(bool bInEjected)
{
    bEjected = Game.IsValid() && bInEjected;

    // Nobody plays a simulation, so the keys stay with the editor
    Editor.GetApplication().GetSubsystem<SInputSubsystem>().SetActionsMuted(bEjected || bSimulatingPrefab);
    SwapDebugDrawing();
}

void MEditorPlay::SwapDebugDrawing()
{
    SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr || bGameDebug == IsViewingGame())
    {
        return;
    }
    bGameDebug = IsViewingGame();
    const FString Shown = Debug->GetShownList();
    const FString ShownMode = FString(Debug->GetMode());
    Debug->SetShownList(OtherDebugShown);

    // Leaving a mode goes back to the normal picture
    Debug->SetShown(OtherDebugMode.IsEmpty() ? ShownMode : OtherDebugMode, !OtherDebugMode.IsEmpty());
    OtherDebugShown = Shown;
    OtherDebugMode = ShownMode;
}

float MEditorPlay::GetTimeScale() const
{
    return Editor.GetApplication().GetTimeScale();
}

void MEditorPlay::SetTimeScale(float Scale)
{
    if (const TResult<void> Set =
            Editor.GetApplication().GetSubsystem<MSettingRegistry>().SetValue(FTimeSettings::TimeScaleName, FString::Format("{}", Scale), ESettingLayer::Console);
        Set.IsError())
    {
        LLogLibrary::Warning(LogEditor, "{}", Set.GetError().Message);
    }
}
