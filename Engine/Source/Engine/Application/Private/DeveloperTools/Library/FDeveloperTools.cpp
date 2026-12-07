#include "DeveloperTools/Library/FDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "DeveloperTools/MLogHistory.h"
    #include "FileSystem/Library/FFileSystem.h"
    #include "FileSystem/Library/FPath.h"
    #include "Input/MInput.h"
    #include "Platform/Library/FPlatformPaths.h"
    #include "Profiling/MTraceRecording.h"
    #include "Rendering/MRenderer.h"
    #include "UI/MUIContext.h"

void FDeveloperTools::Update(FDeveloperToolsData& Data, MApplication& Application)
{
    MUIContext& UI = Application.GetUI();
    if (Data.ToggleKey.IsSet() && Application.GetInput().WasKeyPressed(Data.ToggleKey.GetValue()))
    {
        UI.SetPanelsVisible(!UI.ArePanelsVisible());
    }
}

bool FDeveloperTools::IsMenuBarShown(const FDeveloperToolsData& Data, MApplication& Application)
{
    return Data.ToggleKey.IsSet() && Application.GetUI().ArePanelsVisible();
}

TArray<FStatRow> FDeveloperTools::GetStats(MApplication& Application)
{
    #if ENGINE_BUILD_DEBUG
    static constexpr FStringView BuildName = "Debug";
    #else
    static constexpr FStringView BuildName = "Development";
    #endif
    const float FrameRate = Application.GetFrameRate();
    const FVector2 OutputSize = Application.GetRenderer().GetOutputSize();
    TArray<FStatRow> Rows;
    Rows.Add({"Frame rate", FrameRate > 0.0f ? FString::Format("{:.0f} fps", FrameRate) : FString("measuring...")});
    Rows.Add({"Frame time", FrameRate > 0.0f ? FString::Format("{:.2f} ms", 1000.0f / FrameRate) : FString("-")});
    Rows.Add({"Frames", FString::Format("{}", Application.GetFrameCount()), true});
    Rows.Add({"Fixed step", FString::Format("{:.0f} Hz", 1.0f / Application.GetFixedDeltaTime())});
    Rows.Add({"Window", FString::Format("{:.0f} x {:.0f} px", OutputSize.X, OutputSize.Y)});
    Rows.Add({"UI scale", FString::Format("{:.2f}", Application.GetUI().GetScale())});
    Rows.Add({"Build", FString(BuildName)});
    return Rows;
}

FLogView FDeveloperTools::GetLog(const FDeveloperToolsData& Data, const MLogHistory& History)
{
    FLogView View;
    const TArray<FLogLine> Lines = History.GetLines();
    View.Total = Lines.Num();
    for (const FLogLine& Line : Lines)
    {
        const bool bLevelShown = Data.LogLevelFilter == 0 || (Data.LogLevelFilter == 1 && Line.Level >= ELogLevel::Warning) || Line.Level == ELogLevel::Error;
        if (bLevelShown && (Data.LogFilter.IsEmpty() || Line.Category.Contains(Data.LogFilter, ECaseSensitivity::Insensitive) || Line.Message.Contains(Data.LogFilter, ECaseSensitivity::Insensitive)))
        {
            View.Shown.Add(Line);
        }
    }
    return View;
}

void FDeveloperTools::SetLogFilter(FDeveloperToolsData& Data, FStringView Filter)
{
    Data.LogFilter = FString(Filter);
}

void FDeveloperTools::SetLogLevel(FDeveloperToolsData& Data, int32 Level)
{
    Data.LogLevelFilter = FMath::Clamp(Level, 0, 2);
}

void FDeveloperTools::ClearLog(MLogHistory& History)
{
    History.Clear();
}

#endif
