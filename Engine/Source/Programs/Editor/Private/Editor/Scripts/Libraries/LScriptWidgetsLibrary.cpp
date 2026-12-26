#include "Editor/Scripts/Libraries/LScriptWidgetsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Editor/Objects/MEditor.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIWidgetRecorder.h"

/** The frames until the recorder has a whole frame, also when it was off */
static constexpr int32 FramesToRecord = 3;

FCommandResult LScriptWidgetsLibrary::RunLater(MEditor& Editor, TFunction<TResult<FCommandResult>()> Run)
{
    FCommandResult Result;
    Result.Later = [&Editor, Run = MoveTemp(Run), Frames = FramesToRecord, Next = TFunction<TOptional<TResult<FCommandResult>>()>()]() mutable
        -> TOptional<TResult<FCommandResult>>
    {
        if (Next)
        {
            return Next();
        }
        Editor.GetApplication().GetUI().GetRecorder().Start();
        if (Frames > 0)
        {
            --Frames;
            return {};
        }

        // What runs can wait for more itself, such as for a picture
        TResult<FCommandResult> Done = Run();
        if (Done.IsOk() && Done->Later)
        {
            Next = MoveTemp(Done->Later);
            return {};
        }
        return Done;
    };
    return Result;
}

TResult<void> LScriptWidgetsLibrary::Find(MEditor& Editor, FStringView Name, FVector2& OutMin, FVector2& OutMax)
{
    const int32 Split = Name.Find("/");
    const FStringView Type = Split != IndexNone ? Name.Left(Split) : FStringView();
    const FStringView Id = Split != IndexNone ? Name.Mid(Split + 1) : Name;
    const TArrayView<const FUIWidgetRecord> Widgets = Editor.GetApplication().GetUI().GetRecorder().GetLastFrame();
    for (int32 Index = Widgets.Num() - 1; Index >= 0; --Index)
    {
        const FUIWidgetRecord& Widget = Widgets[Index];
        const bool bNamed = Widget.Id == Name || (Widget.Id == Id && Widget.Type == Type);
        if (bNamed && Widget.Max.X > Widget.Min.X && Widget.Max.Y > Widget.Min.Y)
        {
            OutMin = Widget.Min;
            OutMax = Widget.Max;
            return {};
        }
    }
    return MakeError("Nothing called '{}' shows.", Name);
}

TResult<void> LScriptWidgetsLibrary::FindAround(MEditor& Editor, FStringView Names, float Margin, FVector2& OutMin, FVector2& OutMax)
{
    bool bFirst = true;
    for (const FString& Each : FString(Names).Split(",", true))
    {
        FVector2 Min;
        FVector2 Max;
        ENGINE_RETURN_IF_ERROR(Find(Editor, Each.View().TrimStartAndEnd(), Min, Max));
        OutMin = bFirst ? Min : FVector2(LMathLibrary::Min(OutMin.X, Min.X), LMathLibrary::Min(OutMin.Y, Min.Y));
        OutMax = bFirst ? Max : FVector2(LMathLibrary::Max(OutMax.X, Max.X), LMathLibrary::Max(OutMax.Y, Max.Y));
        bFirst = false;
    }
    if (bFirst)
    {
        return MakeError("Give at least one name.");
    }
    OutMin -= FVector2(Margin, Margin);
    OutMax += FVector2(Margin, Margin);
    return {};
}
