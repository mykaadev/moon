#include "Editor/Objects/MEditorPlay.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Objects/MEditor.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Input/Types/FTouchSettings.h"
#include "World/Objects/MWorld.h"

/** When the commands of a running game work, for the one who tries them without a game */
static constexpr FStringView WhilePlaying = "while the game plays";

void MEditorPlay::RegisterCommands(MCommandRegistry& Commands)
{
    RegisterStartCommands(Commands);
    RegisterRunCommands(Commands);
}

void MEditorPlay::RegisterStartCommands(MCommandRegistry& Commands)
{
    FCommandDesc PlayCommand("play.start", "Play in Viewport");
    PlayCommand.Category = "Play";
    PlayCommand.Description =
        "Runs the game in the viewport, in a world of its own. The edit world stays as it is.";
    PlayCommand.Shortcut = "Alt P";
    PlayCommand.Inputs.Add(
        FCommandInput::MakeOptional("simulate", "bool", "Run the world without giving the game its controls"));
    PlayCommand.RunsWhen = "while the game is stopped";
    PlayCommand.Inputs.Add(FCommandInput::MakeOptional("here", "bool", "Start the player in the middle of the view"));
    PlayCommand.CanRun = [this]()
    {
        return Editor.CanEdit();
    };
    PlayCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunPlay(Arguments);
    };
    Commands.Register(MoveTemp(PlayCommand));

    FCommandDesc EjectCommand("play.eject", "Free the View");
    EjectCommand.Category = "Play";
    EjectCommand.Description = "While playing, leaves the game camera to look around; again to return.";
    EjectCommand.Shortcut = "F8";
    EjectCommand.CanRun = [this]()
    {
        return IsPlaying();
    };
    EjectCommand.RunsWhen = FString(WhilePlaying);
    EjectCommand.Run = [this](const FCommandArguments&)
    {
        return RunEject();
    };
    Commands.Register(MoveTemp(EjectCommand));

    FCommandDesc FreeMouseCommand("play.freeMouse", "Free the Mouse");
    FreeMouseCommand.Category = "Play";
    FreeMouseCommand.Description = "While playing, lets go of the mouse so the editor's buttons can be clicked; a click on the game takes it back.";
    FreeMouseCommand.Shortcut = "Shift F1";
    FreeMouseCommand.CanRun = [this]()
    {
        return IsPlaying();
    };
    FreeMouseCommand.RunsWhen = FString(WhilePlaying);
    FreeMouseCommand.Run = [this](const FCommandArguments&)
    {
        SInputSubsystem& Input = Editor.GetApplication().GetSubsystem<SInputSubsystem>();
        Input.SetMouseFreed(!Input.IsMouseFreed());
        return FCommandResult(Input.IsMouseFreed() ? FString("The mouse is free; click the game to give it back.")
                                                   : FString("The game has the mouse again."));
    };
    Commands.Register(MoveTemp(FreeMouseCommand));

    FCommandDesc TouchCommand("play.touch", "Touch with the Mouse");
    TouchCommand.Category = "Play";
    TouchCommand.Description = "The left mouse button is a finger in the game, to try touch without a touch screen; again for a mouse. Resets when the editor closes.";
    TouchCommand.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        MSettingRegistry& Settings = Editor.GetApplication().GetSubsystem<MSettingRegistry>();
        const bool bTouch = !Settings.GetSettings<FTouchSettings>().bMouseIsFinger;
        ENGINE_RETURN_IF_ERROR(Settings.SetValue("touch.MouseIsFinger", bTouch ? "true" : "false", ESettingLayer::Console));
        return FCommandResult(FString(bTouch ? "The left mouse button is a finger in the game." : "The mouse is a mouse in the game."));
    };
    Commands.Register(MoveTemp(TouchCommand));

    FCommandDesc TimeScaleCommand("play.timeScale", "Set Game Speed");
    TimeScaleCommand.Category = "Play";
    TimeScaleCommand.Description = "0.5 is half speed. Resets when the editor closes.";
    TimeScaleCommand.Inputs.Add(FCommandInput::MakeRequired("scale", "number", "From 0 to 10"));
    TimeScaleCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunTimeScale(Arguments);
    };
    Commands.Register(MoveTemp(TimeScaleCommand));
}

TResult<FCommandResult> MEditorPlay::RunPlay(const FCommandArguments& Arguments)
{
    const bool bSimulate = Arguments.IsOn("simulate");
    Start(bSimulate, Arguments.IsOn("here") ? TOptional<FVector>(Editor.GetViewCenter()) : TOptional<FVector>());
    return FCommandResult(FString::Format("{} {}.", bSimulate ? "Simulating" : "Playing", Editor.GetProjectTitle()));
}

TResult<FCommandResult> MEditorPlay::RunEject()
{
    SetEjected(!bEjected);
    return FCommandResult(bEjected ? FString("The view is free, and the game's controls are muted.")
                                   : FString("The game has its view and controls back."));
}

TResult<FCommandResult> MEditorPlay::RunTimeScale(const FCommandArguments& Arguments)
{
    const FString& Typed = Arguments.GetArgument("scale");
    const TOptional<double> Scale = Typed.ToDouble();
    if (!Scale.IsSet() || Scale.GetValue() < 0.0 || Scale.GetValue() > 10.0)
    {
        return MakeError("The game speed must be a number from 0 to 10, not '{}'.", Typed);
    }
    SetTimeScale(static_cast<float>(Scale.GetValue()));
    return FCommandResult(FString::Format("Game speed {}.", GetTimeScale()));
}

void MEditorPlay::RegisterRunCommands(MCommandRegistry& Commands)
{
    const auto IsInPlay = [this]()
    {
        return IsPlaying();
    };

    FCommandDesc PauseCommand("play.pause", "Pause");
    PauseCommand.Category = "Play";
    PauseCommand.Description = "Pauses the game, or lets it run again.";
    PauseCommand.Inputs = {FCommandInput::MakeOptional("on", "bool", "Whether it is paused then; left out, the other way than now")};
    PauseCommand.CanRun = IsInPlay;
    PauseCommand.RunsWhen = FString(WhilePlaying);
    PauseCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunPause(Arguments);
    };
    Commands.Register(MoveTemp(PauseCommand));

    FCommandDesc StepCommand("play.step", "Step One Frame");
    StepCommand.Category = "Play";
    StepCommand.Description = "While paused, runs the game for one fixed step, or for as many as --frames says.";
    StepCommand.Inputs = {FCommandInput::MakeOptional("frames", "number", "How many fixed steps, up to 36000; left out: 1")};
    StepCommand.CanRun = [this]()
    {
        return IsPlaying() && bPaused;
    };
    StepCommand.RunsWhen = "while the game is paused";
    StepCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunStep(Arguments);
    };
    Commands.Register(MoveTemp(StepCommand));

    FCommandDesc StopCommand("play.stop", "Stop");
    StopCommand.Category = "Play";
    StopCommand.Description =
        "Ends the game or the prefab's simulation and throws the play world away; the edit world shows again.";
    StopCommand.Shortcut = "Esc";
    StopCommand.CanRun = IsInPlay;
    StopCommand.RunsWhen = FString(WhilePlaying);
    StopCommand.Run = [this](const FCommandArguments&)
    {
        Stop();
        return FCommandResult("Stopped.");
    };
    Commands.Register(MoveTemp(StopCommand));

    FCommandDesc SimulateCommand("prefab.simulate", "Simulate Prefab");
    SimulateCommand.Category = "Play";
    SimulateCommand.Description = "Runs a copy of the open prefab in the play world, with its physics, flipbooks and "
                                  "behaviors but no game. Stop throws the copy away.";
    SimulateCommand.RunsWhen = "while a prefab is in front and the game is stopped";
    SimulateCommand.CanRun = [this]()
    {
        return Editor.CanEdit() && Editor.GetActiveDocument() > 0;
    };
    SimulateCommand.Run = [this](const FCommandArguments&)
    {
        return RunSimulatePrefab();
    };
    Commands.Register(MoveTemp(SimulateCommand));
}

TResult<FCommandResult> MEditorPlay::RunPause(const FCommandArguments& Arguments)
{
    if (Arguments.FindArgument("on") == nullptr || Arguments.IsOn("on") != bPaused)
    {
        TogglePause();
    }
    return FCommandResult(bPaused ? FString("Paused.") : FString("Running."));
}

TResult<FCommandResult> MEditorPlay::RunSimulatePrefab()
{
    SimulatePrefab();
    return FCommandResult(FString::Format("Simulating {}.", Editor.GetActiveFile().GetName()));
}

TResult<FCommandResult> MEditorPlay::RunStep(const FCommandArguments& Arguments)
{
    static constexpr int32 MaxSteps = 36000;
    const TOptional<int32> Count = FString(Arguments.GetArgumentOr("frames", "1")).ToInt32();
    if (!Count.IsSet() || Count.GetValue() < 1 || Count.GetValue() > MaxSteps)
    {
        return MakeError("--frames takes a whole number from 1 to {}, not '{}'.", MaxSteps, Arguments.GetArgument("frames"));
    }
    if (Editor.GetApplication().GetTimeScale() <= 0.0f)
    {
        return MakeError("The game's speed is 0, so no step comes. Choose another speed first.");
    }

    // Few at a time, so that no more run when nobody waits for them any longer
    FCommandResult Result;
    Result.Later = [this, Count = Count.GetValue(), Left = Count.GetValue()]() mutable -> TOptional<TResult<FCommandResult>>
    {
        if (!IsPlaying())
        {
            return TResult<FCommandResult>(MakeError("The game stopped before all steps ran."));
        }
        if (Editor.GetApplication().GetWorldStepsLeft() > 0)
        {
            return {};
        }
        if (Left > 0)
        {
            const int32 Steps = LMathLibrary::Min(Left, 10);
            Editor.GetApplication().StepWorld(Steps);
            Left -= Steps;
            return {};
        }
        return TResult<FCommandResult>(FCommandResult(FString::Format("The game ran {}.", FString::FormatCount(Count, "step", "steps"))));
    };
    return Result;
}
