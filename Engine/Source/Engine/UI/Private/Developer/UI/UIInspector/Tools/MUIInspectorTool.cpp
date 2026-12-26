#include "UI/UIInspector/Tools/MUIInspectorTool.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanels.h"
#include "UI/Types/FUIStyle.h"
#include "UI/UIInspector/Libraries/LUIInspectorLibrary.h"

MUIInspectorTool::MUIInspectorTool(MUIPanelRegistry& InPanels, const MSettingRegistry& InSettings)
    : Panels(InPanels), Settings(InSettings), Panel(*this)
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
    if (LUIInspectorLibrary::ApplyTokenEdits(Data, Style))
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

const MSettingRegistry& MUIInspectorTool::GetSettings() const
{
    return Settings;
}

TResult<FCommandResult> MUIInspectorTool::RunInspect(const FCommandArguments& Arguments)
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

    const TResult<FVector2> Point = LUIInspectorLibrary::ParsePoint(*At);
    ENGINE_RETURN_IF_ERROR(Point);
    const MUIWidgetRecorder& Recorder = Context->GetRecorder();
    if (!Recorder.IsRecording() || Recorder.GetLastFrame().IsEmpty())
    {
        return MakeError("The UI inspector has no frame to look at. Open it with ui.inspect, wait a frame, then ask again.");
    }
    const TArrayView<const FUIWidgetRecord> Widgets = Recorder.GetLastFrame();
    const TArray<int32> Path = LUIInspectorLibrary::FindPathAt(Widgets, Point.GetValue());
    LUIInspectorLibrary::Pick(Data, Widgets, Path);
    if (const FString* const File = Arguments.FindArgument("file"))
    {
        const TResult<void> Written = LFileSystemLibrary::WriteTextFile(*File, LUIInspectorLibrary::DescribePath(Widgets, Path));
        ENGINE_RETURN_IF_ERROR(Written);
    }
    FCommandResult Result;
    Result.Message = LUIInspectorLibrary::DescribeWidget(Widgets, Path);
    return Result;
}

TResult<FCommandResult> MUIInspectorTool::RunPick()
{
    if (MUIContext::FindCurrent() == nullptr)
    {
        return MakeError("The UI inspector needs a window that draws a UI, and this program has none.");
    }
    LUIInspectorLibrary::SetPicking(Data, !Panels.IsOpen(FUIPanels::Inspector) || !Data.bPicking);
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

TResult<FCommandResult> MUIInspectorTool::RunStyle(const FCommandArguments& Arguments)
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
    const TOptional<FString> Current = LUIInspectorLibrary::GetTokenText(Style, *Token);
    if (!Current.IsSet())
    {
        return MakeError("'{}' is no style token. Give a color or size of the style, such as Accent or FramePadding.", *Token);
    }
    if (Value == nullptr)
    {
        ResetToken(*Token);
        FCommandResult Result;
        Result.Message = FString::Format("{} is back to {}.", *Token, LUIInspectorLibrary::GetTokenText(Context->GetStyle(), *Token).Get(FString()));
        return Result;
    }
    if (FUIStyle Check = Style; !LUIInspectorLibrary::SetToken(Check, *Token, *Value))
    {
        return MakeError("'{}' is no value for {}, which is now {}.", *Value, *Token, Current.GetValue());
    }
    LUIInspectorLibrary::EditToken(Data, Style, *Token, *Value);
    static_cast<void>(LUIInspectorLibrary::ApplyTokenEdits(Data, Style));
    Context->SetStyle(Style);
    FCommandResult Result;
    Result.Message = FString::Format("{} is {} until reset; the theme is unchanged.", *Token, LUIInspectorLibrary::GetTokenText(Style, *Token).Get(FString()));
    return Result;
}

void MUIInspectorTool::TogglePick()
{
    LUIInspectorLibrary::SetPicking(Data, !Data.bPicking);
}

void MUIInspectorTool::EndPick()
{
    LUIInspectorLibrary::SetPicking(Data, false);
}

void MUIInspectorTool::Pick(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path)
{
    LUIInspectorLibrary::Pick(Data, Widgets, Path);
}

void MUIInspectorTool::ToggleFold(const FUIInspectorRow& Row)
{
    LUIInspectorLibrary::ToggleFold(Data, Row);
}

bool MUIInspectorTool::TakeReveal(const FUIInspectorRow& Row)
{
    return LUIInspectorLibrary::TakeReveal(Data, Row);
}

void MUIInspectorTool::SetShown(const FUIWidgetRecord* Widget)
{
    LUIInspectorLibrary::SetShown(Data, Widget);
}

void MUIInspectorTool::EditToken(FStringView Token, FStringView Text)
{
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        LUIInspectorLibrary::EditToken(Data, Context->GetStyle(), Token, Text);
    }
}

void MUIInspectorTool::ResetToken(FStringView Token)
{
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        FUIStyle Style = Context->GetStyle();
        LUIInspectorLibrary::ResetToken(Data, Style, Token);
        Context->SetStyle(Style);
    }
}

void MUIInspectorTool::ResetTokens()
{
    if (MUIContext* const Context = MUIContext::FindCurrent())
    {
        FUIStyle Style = Context->GetStyle();
        LUIInspectorLibrary::ResetTokens(Data, Style);
        Context->SetStyle(Style);
    }
}

TResult<FString> MUIInspectorTool::OpenCode(FStringView File, int32 Line) const
{
    return LUIInspectorLibrary::OpenCode(Settings, File, Line);
}
