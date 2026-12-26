#include "Application/Stats/Libraries/LStatsLibrary.h"

#include "Application/Objects/MFrameClock.h"
#include "Application/Types/FTimeSettings.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Objects/MRenderer.h"

TArray<FStatRow> LStatsLibrary::GetRows(const MFrameClock& Clock, const MSettingRegistry& Settings, const MRenderer& Renderer, float UIScale)
{
    const float FrameRate = Clock.GetFrameRate();
    const FVector2 OutputSize = Renderer.GetOutputSize();
    TArray<FStatRow> Rows;
    Rows.Add(FStatRow("Frame rate", FrameRate > 0.0f ? FString::Format("{:.0f} fps", FrameRate) : FString("measuring...")));
    Rows.Add(FStatRow("Frame time", FrameRate > 0.0f ? FString::Format("{:.2f} ms", 1000.0f / FrameRate) : FString("-")));
    Rows.Add(FStatRow("Frames", FString::Format("{}", Clock.GetFrameCount()), true));
    Rows.Add(FStatRow("Fixed step", FString::Format("{:.0f} Hz", Settings.GetSettings<FTimeSettings>().FixedStepRate)));
    Rows.Add(FStatRow("Window", FString::Format("{:.0f} x {:.0f} px", OutputSize.X, OutputSize.Y)));
    Rows.Add(FStatRow("UI scale", FString::Format("{:.2f}", UIScale)));
    Rows.Add(FStatRow("Build", FString(LBuildLibrary::GetConfigurationName())));
    return Rows;
}

TArray<FString> LStatsLibrary::GetCornerLines(const FStatsCorner& Corner, const MFrameClock& Clock, const MSettingRegistry& Settings)
{
    TArray<FString> Lines;
    const float FrameRate = Clock.GetFrameRate();
    if (Corner.bFrameRate)
    {
        Lines.Add(FrameRate > 0.0f ? FString::Format("{:.0f} fps  {:.2f} ms", FrameRate, 1000.0f / FrameRate) : FString("measuring\xE2\x80\xA6"));
    }
    if (!Corner.bFrameTimes)
    {
        return Lines;
    }

    // The newest complete frame of the trace: the loop records its own zones
    const FString MaxSteps = FString::Format("{}", Settings.GetSettings<FTimeSettings>().MaxStepsPerFrame);
    LTraceLibrary::ReadFrames([&Lines, &MaxSteps](TArrayView<const FTraceFrame> Frames)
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
        for (const FTraceTimer& Timer : LTraceLibrary::ComputeTimers(Frame))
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
    if (Lines.Num() <= (Corner.bFrameRate ? 1 : 0))
    {
        Lines.Add("measuring\xE2\x80\xA6");
    }
    if (!LTraceLibrary::IsRecording())
    {
        Lines.Add(FString(PausedLine));
    }
    return Lines;
}
