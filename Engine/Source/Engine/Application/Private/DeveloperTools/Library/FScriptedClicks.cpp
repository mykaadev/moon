#include "DeveloperTools/Library/FScriptedClicks.h"

#include "UI/MUIContext.h"

TResult<TArray<FScriptedClick>> FScriptedClicks::Parse(FStringView Text)
{
    TArray<FScriptedClick> Clicks;
    for (const FString& Click : FString(Text).Split(";", true))
    {
        const TArray<FString> FrameAndRest = Click.Split(":", true);
        const TArray<FString> Parts = FrameAndRest.Num() == 2 ? FrameAndRest[1].Split(",", true) : TArray<FString>();
        const TOptional<int64> Frame = FrameAndRest.IsEmpty() ? TOptional<int64>() : FrameAndRest[0].View().ToInt64();
        const TOptional<double> X = Parts.Num() >= 2 ? Parts[0].View().ToDouble() : TOptional<double>();
        const TOptional<double> Y = Parts.Num() >= 2 ? Parts[1].View().ToDouble() : TOptional<double>();
        if (!Frame.IsSet() || !X.IsSet() || !Y.IsSet() || Frame.GetValue() < 0)
        {
            return MakeError("-Click takes frame:x,y, or frame:x,y, then right, move, down or up, separated by ';', such as -Click=40:1200,300,right. '{}' is not one.", Click);
        }
        const FString Kind = Parts.Num() >= 3 ? Parts[2] : FString();
        Clicks.Add({
            .Frame = static_cast<uint64>(Frame.GetValue()),
            .Position = {static_cast<float>(X.GetValue()), static_cast<float>(Y.GetValue())},
            .bRight = Kind == "right",
            .bMoveOnly = Kind == "move",
            .bPressOnly = Kind == "down",
            .bReleaseOnly = Kind == "up",
        });
    }
    return Clicks;
}

void FScriptedClicks::Apply(TArrayView<const FScriptedClick> Clicks, uint64 FrameCount, MUIContext& UI)
{
    for (const FScriptedClick& Click : Clicks)
    {
        // A move, a press or a release happens only at its frame
        if (Click.bMoveOnly || Click.bPressOnly || Click.bReleaseOnly)
        {
            if (Click.Frame == FrameCount)
            {
                UI.AddMousePosition(Click.Position);
                if (Click.bPressOnly || Click.bReleaseOnly)
                {
                    UI.AddMouseButton(false, Click.bPressOnly);
                }
            }
        }
        // A click's mouse arrives a frame before it presses, as a hand's would, so widgets that wait a frame for the hover take it
        else if (Click.Frame == FrameCount + 1)
        {
            UI.AddMousePosition(Click.Position);
        }
        else if (Click.Frame == FrameCount)
        {
            UI.AddMousePosition(Click.Position);
            UI.AddMouseButton(Click.bRight, true);
        }
        else if (Click.Frame + 1 == FrameCount)
        {
            UI.AddMouseButton(Click.bRight, false);
        }
    }
}
