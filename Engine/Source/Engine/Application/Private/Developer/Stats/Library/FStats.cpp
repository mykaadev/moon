#include "Developer/Stats/Library/FStats.h"

#include "Application/MApplication.h"
#include "Misc/Library/FBuild.h"
#include "Rendering/MRenderer.h"
#include "UI/MUIContext.h"

TArray<FStatRow> FStats::GetRows(MApplication& Application)
{
    const float FrameRate = Application.GetFrameRate();
    const FVector2 OutputSize = Application.Get<MRenderer>().GetOutputSize();
    TArray<FStatRow> Rows;
    Rows.Add({"Frame rate", FrameRate > 0.0f ? FString::Format("{:.0f} fps", FrameRate) : FString("measuring...")});
    Rows.Add({"Frame time", FrameRate > 0.0f ? FString::Format("{:.2f} ms", 1000.0f / FrameRate) : FString("-")});
    Rows.Add({"Frames", FString::Format("{}", Application.GetFrameCount()), true});
    Rows.Add({"Fixed step", FString::Format("{:.0f} Hz", 1.0f / Application.GetFixedDeltaTime())});
    Rows.Add({"Window", FString::Format("{:.0f} x {:.0f} px", OutputSize.X, OutputSize.Y)});
    Rows.Add({"UI scale", FString::Format("{:.2f}", Application.GetUI().GetScale())});
    Rows.Add({"Build", FString(FBuild::GetConfigurationName())});
    return Rows;
}
