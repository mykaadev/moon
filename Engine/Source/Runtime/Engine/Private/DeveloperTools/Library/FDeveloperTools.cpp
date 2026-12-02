#include "DeveloperTools/Library/FDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "DeveloperTools/MLogHistory.h"
    #include "Input/MInput.h"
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

FInsightsView FDeveloperTools::GetInsights(const FDeveloperToolsData& Data)
{
    // Copy what the panel needs, so the trace is locked only briefly
    FInsightsView View;
    View.bRecording = FTrace::IsRecording();
    FTrace::ReadFrames([&Data, &View](TArrayView<const FTraceFrame> Frames)
    {
        const int32 First = FMath::Max(0, Frames.Num() - GraphFrames);
        for (int32 Index = First; Index < Frames.Num(); ++Index)
        {
            View.Milliseconds.Add(static_cast<float>(Frames[Index].GetMilliseconds()));
            View.Indices.Add(Frames[Index].Index);
        }
        for (const FTraceFrame& Frame : Frames)
        {
            if (Frame.Index == Data.SelectedFrameIndex)
            {
                View.Selected = Frame;
            }
        }
        if (View.Selected.Index == 0 && !Frames.IsEmpty())
        {
            View.Selected = Frames[Frames.Num() - 1];
        }
    });
    return View;
}

void FDeveloperTools::ToggleRecording(FDeveloperToolsData& Data)
{
    const bool bRecording = FTrace::IsRecording();
    FTrace::SetRecording(!bRecording);
    if (!bRecording)
    {
        Data.SelectedFrameIndex = 0;
    }
}

void FDeveloperTools::SelectFrame(FDeveloperToolsData& Data, uint64 Index)
{
    Data.SelectedFrameIndex = Index;
    FTrace::SetRecording(false);
}

void FDeveloperTools::SelectNextHitch(FDeveloperToolsData& Data, const FInsightsView& View)
{
    // The next frame slower than the 60 fps budget, starting again from the first at the end
    TOptional<uint64> Next;
    TOptional<uint64> First;
    for (int32 Index = 0; Index < View.Indices.Num(); ++Index)
    {
        if (View.Milliseconds[Index] <= Budget60Milliseconds)
        {
            continue;
        }
        First = First.IsSet() ? First : TOptional<uint64>(View.Indices[Index]);
        if (!Next.IsSet() && View.Indices[Index] > View.Selected.Index)
        {
            Next = View.Indices[Index];
        }
    }
    if (const TOptional<uint64> Hitch = Next.IsSet() ? Next : First; Hitch.IsSet())
    {
        SelectFrame(Data, Hitch.GetValue());
    }
}

void FDeveloperTools::ToggleZone(FDeveloperToolsData& Data, FStringView Name)
{
    Data.SelectedZoneName = Name.IsEmpty() || Name == Data.SelectedZoneName ? FString() : FString(Name);
}

EFrameSpeed FDeveloperTools::GetFrameSpeed(float Milliseconds)
{
    if (Milliseconds > Budget60Milliseconds)
    {
        return EFrameSpeed::Hitch;
    }
    return Milliseconds > Budget120Milliseconds ? EFrameSpeed::OverBudget : EFrameSpeed::Fast;
}

FString FDeveloperTools::FormatMilliseconds(float Milliseconds)
{
    if (Milliseconds < 1.0f)
    {
        return FString::Format("{:.0f} \xC2\xB5s", Milliseconds * 1000.0f);
    }
    return FString::Format("{:.2f} ms", Milliseconds);
}

FColor FDeveloperTools::GetZoneColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x35567F, 0x3E6F54, 0x76592A, 0x5E4785, 0x4E5868, 0x874550, 0x3F6286, 0x57507F};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 8]);
}

#endif
