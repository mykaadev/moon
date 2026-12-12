#include "Developer/UIInspector/MUIInspectorTool.h"

#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "Developer/UIInspector/Library/FUIInspector.h"
#include "FileSystem/Library/FFileSystem.h"
#include "UI/Data/FUIPanels.h"
#include "UI/Data/FUIStyle.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/MUIWidgetRecorder.h"

MUIInspectorTool::MUIInspectorTool(MUIPanelRegistry& InPanels, TSetting<FString> InCodeEditor)
    : Panels(InPanels), CodeEditor(InCodeEditor), Panel(*this)
{
}

void MUIInspectorTool::Draw()
{
    MUIContext* const Context = MUIContext::FindCurrent();
    if (Context == nullptr)
    {
        return;
    }
    Context->GetRecorder().Start();

    // Changed tokens hold over other changes to the style, such as a new density
    FUIStyle Style = Context->GetStyle();
    if (FUIInspector::ApplyTokenEdits(Data, Style))
    {
        Context->SetStyle(Style);
    }
    Panel.Draw();
}

TArrayView<const FUIWidgetRecord> MUIInspectorTool::GetLastFrame() const
{
    MUIContext* const Context = MUIContext::FindCurrent();
    return Context != nullptr ? Context->GetRecorder().GetLastFrame() : TArrayView<const FUIWidgetRecord>();
}

FString MUIInspectorTool::GetCodeEditor() const
{
    return CodeEditor.IsValid() ? CodeEditor.Get() : FString();
}

TResult<FCommandResult> MUIInspectorTool::RunInspect(const MCommandArguments& Arguments)
{
    MUIContext* const Context = MUIContext::FindCurrent();
    if (Context == nullptr)
    {
        return MakeError("The UI inspector needs a window that draws a UI, and this program has none.");
    }
    const FString* const At = Arguments.FindArgument("at");
    if (At == nullptr)
    {
        if (Panels.IsOpen(FUIPanels::Inspector))
        {
            Panels.SetOpen(FUIPanels::Inspector, false);
            FCommandResult Closed;
            Closed.Message = "Closed the UI inspector.";
            return Closed;
        }
        Panels.SetOpen(FUIPanels::Inspector, true);
        FCommandResult Opened;
        Opened.Message = "Opened the UI inspector. Widgets record from the next frame.";
        return Opened;
    }

    const TResult<FVector2> Point = FUIInspector::ParsePoint(*At);
    ENGINE_RETURN_IF_ERROR(Point);
    const MUIWidgetRecorder& Recorder = Context->GetRecorder();
    if (!Recorder.IsRecording() || Recorder.GetLastFrame().IsEmpty())
    {
        return MakeError("The UI inspector has no frame to look at. Open it with ui.inspect, wait a frame, then ask again.");
    }
    const TArrayView<const FUIWidgetRecord> Widgets = Recorder.GetLastFrame();
    const TArray<int32> Path = FUIInspector::FindPathAt(Widgets, Point.GetValue());
    FUIInspector::Pick(Data, Widgets, Path);
    if (const FString* const File = Arguments.FindArgument("file"))
    {
        const TResult<void> Written = FFileSystem::WriteTextFile(*File, FUIInspector::DescribePath(Widgets, Path));
        ENGINE_RETURN_IF_ERROR(Written);
    }
    FCommandResult Result;
    Result.Message = FUIInspector::DescribeWidget(Widgets, Path);
    return Result;
}

TResult<FCommandResult> MUIInspectorTool::RunPick()
{
    if (MUIContext::FindCurrent() == nullptr)
    {
        return MakeError("The UI inspector needs a window that draws a UI, and this program has none.");
    }
    FUIInspector::SetPicking(Data, !Panels.IsOpen(FUIPanels::Inspector) || !Data.bPicking);
    Panels.SetOpen(FUIPanels::Inspector, true);
    FCommandResult Result;
    Result.Message = Data.bPicking ? "Picking: click any widget, or press Esc." : "Stopped picking.";
    return Result;
}

TResult<FCommandResult> MUIInspectorTool::RunCode()
{
    if (!Panels.IsOpen(FUIPanels::Inspector))
    {
        return MakeError("The UI inspector is closed. Open it with ui.inspect and pick a widget, then open its code.");
    }
    const TResult<FString> Opened = OpenCode(Data.ShownFile, Data.ShownLine);
    ENGINE_RETURN_IF_ERROR(Opened);
    FCommandResult Result;
    Result.Message = Opened.GetValue();
    return Result;
}

TResult<FCommandResult> MUIInspectorTool::RunStyle(const MCommandArguments& Arguments)
{
    MUIContext* const Context = MUIContext::FindCurrent();
    if (Context == nullptr)
    {
        return MakeError("Style tokens need a window that draws a UI, and this program has none.");
    }
    FUIStyle Style = Context->GetStyle();
    const FString* const Token = Arguments.FindArgument("token");
    const FString* const Value = Arguments.FindArgument("value");
    if (Token == nullptr)
    {
        ResetTokens();
        FCommandResult Result;
        Result.Message = "Every style token is back to its value.";
        return Result;
    }
    const TOptional<FString> Current = FUIInspector::GetTokenText(Style, *Token);
    if (!Current.IsSet())
    {
        return MakeError("'{}' is no style token. Give a color or size of the style, such as Accent or FramePadding.", *Token);
    }
    if (Value == nullptr)
    {
        ResetToken(*Token);
        FCommandResult Result;
        Result.Message = FString::Format("{} is back to {}.", *Token, FUIInspector::GetTokenText(Context->GetStyle(), *Token).Get(FString()));
        return Result;
    }
    if (FUIStyle Check = Style; !FUIInspector::SetToken(Check, *Token, *Value))
    {
        return MakeError("'{}' is no value for {}, which is now {}.", *Value, *Token, Current.GetValue());
    }
    FUIInspector::EditToken(Data, Style, *Token, *Value);
    static_cast<void>(FUIInspector::ApplyTokenEdits(Data, Style));
    Context->SetStyle(Style);
    FCommandResult Result;
    Result.Message = FString::Format("{} is {} until reset; the theme is unchanged.", *Token, FUIInspector::GetTokenText(Style, *Token).Get(FString()));
    return Result;
}

void MUIInspectorTool::TogglePick()
{
    FUIInspector::SetPicking(Data, !Data.bPicking);
}

void MUIInspectorTool::EndPick()
{
    FUIInspector::SetPicking(Data, false);
}

void MUIInspectorTool::Pick(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path)
{
    FUIInspector::Pick(Data, Widgets, Path);
}

void MUIInspectorTool::ToggleFold(const FUIInspectorRow& Row)
{
    FUIInspector::ToggleFold(Data, Row);
}

bool MUIInspectorTool::TakeReveal(const FUIInspectorRow& Row)
{
    return FUIInspector::TakeReveal(Data, Row);
}

void MUIInspectorTool::SetShown(const FUIWidgetRecord* Widget)
{
    FUIInspector::SetShown(Data, Widget);
}

void MUIInspectorTool::EditToken(FStringView Token, FStringView Text)
{
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        FUIInspector::EditToken(Data, Context->GetStyle(), Token, Text);
    }
}

void MUIInspectorTool::ResetToken(FStringView Token)
{
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        FUIStyle Style = Context->GetStyle();
        FUIInspector::ResetToken(Data, Style, Token);
        Context->SetStyle(Style);
    }
}

void MUIInspectorTool::ResetTokens()
{
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        FUIStyle Style = Context->GetStyle();
        FUIInspector::ResetTokens(Data, Style);
        Context->SetStyle(Style);
    }
}

TResult<FString> MUIInspectorTool::OpenCode(FStringView File, int32 Line) const
{
    return FUIInspector::OpenCode(GetCodeEditor(), File, Line);
}
