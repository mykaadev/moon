#include "DeveloperTools/Library/FDeveloperConsole.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Console/MConsole.h"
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
