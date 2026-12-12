#include "Developer/Stats/Library/FStats.h"

#include "Application/Data/FTimeSettings.h"
#include "Application/MFrameClock.h"
#include "Misc/Library/FBuild.h"
#include "Rendering/MRenderer.h"
#include "Settings/MSettings.h"

TArray<FStatRow> FStats::GetRows(const MFrameClock& Clock, const MSettings& Settings, const MRenderer& Renderer, float UIScale)
{
    const float FrameRate = Clock.GetFrameRate();
    const FVector2 OutputSize = Renderer.GetOutputSize();
    TArray<FStatRow> Rows;
    Rows.Add({"Frame rate", FrameRate > 0.0f ? FString::Format("{:.0f} fps", FrameRate) : FString("measuring...")});
    Rows.Add({"Frame time", FrameRate > 0.0f ? FString::Format("{:.2f} ms", 1000.0f / FrameRate) : FString("-")});
    Rows.Add({"Frames", FString::Format("{}", Clock.GetFrameCount()), true});
    Rows.Add({"Fixed step", FString::Format("{:.0f} Hz", Settings.GetSettings<FTimeSettings>().FixedStepRate)});
    Rows.Add({"Window", FString::Format("{:.0f} x {:.0f} px", OutputSize.X, OutputSize.Y)});
    Rows.Add({"UI scale", FString::Format("{:.2f}", UIScale)});
    Rows.Add({"Build", FString(FBuild::GetConfigurationName())});
    return Rows;
}
