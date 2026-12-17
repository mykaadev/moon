#include "DeveloperTools/Library/FDeveloperConsole.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Console/MConsole.h"
    #include "Input/MInput.h"
    #include "Misc/Library/FBuild.h"
    #include "Profiling/Library/FTrace.h"
    #include "Settings/MSettings.h"

void FDeveloperConsole::Start(FDeveloperConsoleData& Data, MApplication& Application)
{
    MConsole& Console = Application.GetConsole();
    FConsoleCommandDesc FrameRate;
    FrameRate.Name = "stat fps";
    FrameRate.Description = "Show or hide the frame rate";
    FrameRate.Run = [&Data](MConsole&, TArrayView<const FString>)
    {
        Data.bShowFrameRate = !Data.bShowFrameRate;
    };
    Console.RegisterCommand(MoveTemp(FrameRate));

    FConsoleCommandDesc FrameTimes;
    FrameTimes.Name = "stat unit";
    FrameTimes.Description = "Show or hide the frame, game, render and UI times";
    FrameTimes.Run = [&Data](MConsole&, TArrayView<const FString>)
    {
        Data.bShowFrameTimes = !Data.bShowFrameTimes;
    };
    Console.RegisterCommand(MoveTemp(FrameTimes));

    FConsoleCommandDesc HideStats;
    HideStats.Name = "stat none";
    HideStats.Description = "Hide the stats";
    HideStats.Run = [&Data](MConsole&, TArrayView<const FString>)
    {
        Data.bShowFrameRate = false;
        Data.bShowFrameTimes = false;
    };
    Console.RegisterCommand(MoveTemp(HideStats));

    Console.Print(FString::Format("{} \xC2\xB7 {} \xC2\xB7 console ready. Type help.", Application.GetTitle(), FBuild::GetConfigurationName()), EConsoleTone::Muted);
    Data.bStarted = true;
}

void FDeveloperConsole::Stop(FDeveloperConsoleData& Data, MApplication& Application)
{
    if (!Data.bStarted)
    {
        return;
    }
    MConsole& Console = Application.GetConsole();
    Console.UnregisterCommand("stat fps");
    Console.UnregisterCommand("stat unit");
    Console.UnregisterCommand("stat none");
    Data.bStarted = false;
}

void FDeveloperConsole::Update(FDeveloperConsoleData& Data, MApplication& Application)
{
    Data.bJustOpened = false;
    if (Data.ToggleKey.IsSet() && Application.GetSubsystem<MInput>().WasKeyPressed(Data.ToggleKey.GetValue()))
    {
        Data.bOpen = !Data.bOpen;
        Data.bJustOpened = Data.bOpen;
        Data.bFocusInput = Data.bOpen;
    }

    // The suggestions follow what was typed by the last frame, so Tab completes what the user sees
    if (Data.bOpen)
    {
        Data.Suggestions = Application.GetConsole().GetSuggestions(Data.Input, FDeveloperConsoleData::MaxSuggestions);
        Data.SelectedSuggestion = FMath::Clamp(Data.SelectedSuggestion, 0, FMath::Max(Data.Suggestions.Num() - 1, 0));
    }
}

void FDeveloperConsole::SetInput(FDeveloperConsoleData& Data, FStringView Input, FStringView Before)
{
    // The key that opened the console does not type into it
    if (Data.bJustOpened)
    {
        Data.Input = FString(Before);
        return;
    }
    if (Input != Data.Input)
    {
        Data.SelectedSuggestion = 0;
    }
    Data.Input = FString(Input);
}

void FDeveloperConsole::Submit(FDeveloperConsoleData& Data, MApplication& Application)
{
    Application.GetConsole().Execute(Data.Input);
    Data.Input.Clear();
    Data.HistoryIndex = -1;
    Data.SelectedSuggestion = 0;
    Data.bFocusInput = true;
}

void FDeveloperConsole::Close(FDeveloperConsoleData& Data)
{
    Data.bOpen = false;
}

void FDeveloperConsole::PickSuggestion(FDeveloperConsoleData& Data, int32 Index)
{
    if (!Data.Suggestions.IsValidIndex(Index))
    {
        return;
    }
    Data.Input = Data.Suggestions[Index].Completion;
    Data.SelectedSuggestion = 0;
    Data.bFocusInput = true;
}

TOptional<FString> FDeveloperConsole::OnFieldKey(FDeveloperConsoleData& Data, MApplication& Application, EUIFieldKey Key)
{
    if (Key == EUIFieldKey::Tab)
    {
        if (Data.Suggestions.IsEmpty())
        {
            return {};
        }
        const FString Completion = Data.Suggestions[Data.SelectedSuggestion].Completion;
        Data.SelectedSuggestion = 0;
        return Completion;
    }

    // With suggestions, Up and Down choose among them; without, they walk the history
    if (!Data.Suggestions.IsEmpty())
    {
        Data.SelectedSuggestion = FMath::Clamp(Data.SelectedSuggestion + (Key == EUIFieldKey::Up ? -1 : 1), 0, Data.Suggestions.Num() - 1);
        return {};
    }
    const TArray<FString>& History = Application.GetConsole().GetHistory();
    if (Key == EUIFieldKey::Up && Data.HistoryIndex + 1 < History.Num())
    {
        ++Data.HistoryIndex;
        return History[Data.HistoryIndex];
    }
    if (Key == EUIFieldKey::Down && Data.HistoryIndex >= 0)
    {
        --Data.HistoryIndex;
        return Data.HistoryIndex >= 0 ? History[Data.HistoryIndex] : FString();
    }
    return {};
}

void FDeveloperConsole::FocusHandled(FDeveloperConsoleData& Data)
{
    Data.bFocusInput = false;
}

bool FDeveloperConsole::IsStatsShown(const FDeveloperConsoleData& Data)
{
    return Data.bShowFrameRate || Data.bShowFrameTimes;
}

TArray<FString> FDeveloperConsole::GetStatsLines(const FDeveloperConsoleData& Data, MApplication& Application)
{
    TArray<FString> Lines;
    const float FrameRate = Application.GetFrameRate();
    if (Data.bShowFrameRate)
    {
        Lines.Add(FrameRate > 0.0f ? FString::Format("{:.0f} fps  {:.2f} ms", FrameRate, 1000.0f / FrameRate) : FString("measuring\xE2\x80\xA6"));
    }
    if (!Data.bShowFrameTimes)
    {
        return Lines;
    }

    // The newest complete frame of the trace: the loop records its own zones
    const FString MaxSteps = FString::Format("{}", Application.GetMaxFixedStepsPerFrame());
    FTrace::ReadFrames([&Lines, &MaxSteps](TArrayView<const FTraceFrame> Frames)
    {
        if (Frames.IsEmpty())
        {
            return;
        }
        const FTraceFrame& Frame = Frames[Frames.Num() - 1];
        double Game = 0.0;
        double Render = 0.0;
        double Tools = 0.0;
        int32 Steps = 0;
        for (const FTraceTimer& Timer : FTrace::ComputeTimers(Frame))
        {
            if (Timer.Name == "Update" || Timer.Name == "FixedUpdate")
            {
                Game += Timer.InclusiveMilliseconds;
            }
            Render += Timer.Name == "Render" ? Timer.InclusiveMilliseconds : 0.0;
            Tools += Timer.Name == "UI" ? Timer.InclusiveMilliseconds : 0.0;
            Steps += Timer.Name == "FixedUpdate" ? Timer.Count : 0;
        }
        Lines.Add(FString::Format("Frame  {:6.2f} ms", Frame.GetMilliseconds()));
        Lines.Add(FString::Format("Game   {:6.2f} ms", Game));
        Lines.Add(FString::Format("Render {:6.2f} ms", Render));
        Lines.Add(FString::Format("UI     {:6.2f} ms", Tools));
        Lines.Add(FString::Format("Steps  {} / {}", Steps, MaxSteps));
    });
    if (Lines.Num() <= (Data.bShowFrameRate ? 1 : 0))
    {
        Lines.Add("measuring\xE2\x80\xA6");
    }
    if (!FTrace::IsRecording())
    {
        Lines.Add("Insights paused");
    }
    return Lines;
}

void FDeveloperConsole::SetVariableFilter(FDeveloperConsoleData& Data, FStringView Filter)
{
    Data.VariableFilter = FString(Filter);
}

void FDeveloperConsole::SetVariableType(FDeveloperConsoleData& Data, int32 Type)
{
    Data.VariableTypeFilter = FMath::Clamp(Type, 0, 2);
}

TArray<FSettingInfo> FDeveloperConsole::GetShownSettings(const FDeveloperConsoleData& Data, const MSettings& Settings)
{
    TArray<FSettingInfo> Shown;
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        const bool bTypeShown = Data.VariableTypeFilter == 0 || (Data.VariableTypeFilter == 1 && Setting.bCheat) || (Data.VariableTypeFilter == 2 && Setting.bReadOnly);
        if (bTypeShown && (Data.VariableFilter.IsEmpty() || Setting.Name.Contains(Data.VariableFilter, ECaseSensitivity::Insensitive)))
        {
            Shown.Add(Setting);
        }
    }
    return Shown;
}

TResult<void> FDeveloperConsole::SetValue(MApplication& Application, FStringView Name, FStringView Value)
{
    return Application.GetSubsystem<MSettings>().SetValue(Name, Value, ESettingLayer::Console);
}

void FDeveloperConsole::ResetValue(MApplication& Application, FStringView Name)
{
    Application.GetSubsystem<MSettings>().ResetValue(Name, ESettingLayer::Console);
}

bool FDeveloperConsole::CanKeepChanges(const MSettings& Settings)
{
    return Settings.HasValues(ESettingLayer::Console) && HasUserFile(Settings);
}

bool FDeveloperConsole::HasUserFile(const MSettings& Settings)
{
    return !Settings.GetFile(ESettingLayer::User).IsEmpty();
}

TResult<void> FDeveloperConsole::KeepChanges(MApplication& Application)
{
    MSettings& Settings = Application.GetSubsystem<MSettings>();
    Settings.MoveValues(ESettingLayer::Console, ESettingLayer::User);
    return Settings.SaveFile(ESettingLayer::User);
}

#endif
