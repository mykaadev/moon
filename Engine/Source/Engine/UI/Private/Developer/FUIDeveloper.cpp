#include "Developer/FUIDeveloper.h"

#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "Developer/UIInspector/Library/FUIInspector.h"
#include "Developer/UIInspector/UI/SUIInspectorPanel.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Modules/MRegistries.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIStyle.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/MUIWidgetRecorder.h"

void FUIDeveloper::Register(MRegistries& Registries, SUIInspectorPanel& Inspector)
{
    MUIPanelRegistry& Panels = Registries.Get<MUIPanelRegistry>();
    Panels.Register({
        .Id = InspectorPanelId,
        .Title = "UI Inspector",
        .Group = "Debug",
        .ToggleCommand = "ui.inspect",
        .Icon = EUIIcon::MousePointer,
        .DefaultDock = EUIDock::Floating,
        .DefaultSize = {560.0f, 640.0f},
        .Draw = [&Inspector]()
    {
        Inspector.Draw();
    },
    });
    Registries.Get<MCommands>().Register({
        .Id = "ui.inspect",
        .Title = "UI Inspector",
        .Category = "UI",
        .Description = "Opens or closes the UI inspector, which records every widget drawn while it is open. With --at, "
                       "picks the widget at that point in the last frame and describes it and every container that holds it.",
        .Inputs =
            {
                {.Name = "at", .Type = "x,y", .Description = "A point of the window, in pixels; left out: open or close"},
                {.Name = "file", .Type = "path", .Description = "With --at: writes the description to this file"},
            },
        .Run = [&Panels, &Inspector](const MCommandArguments& Arguments)
    {
        return RunInspect(Panels, Inspector, Arguments);
    },
    });
    Registries.Get<MCommands>().Register({
        .Id = "ui.pick",
        .Title = "Pick a Widget",
        .Category = "UI",
        .Description = "Opens the UI inspector and starts a pick: the widget under the mouse shows, a click picks it, Esc "
                       "ends the pick. Run again to end it.",
        .Shortcut = "Ctrl Shift C",
        .Run = [&Panels, &Inspector](const MCommandArguments&)
    {
        return RunPick(Panels, Inspector);
    },
    });
    Registries.Get<MCommands>().Register({
        .Id = "ui.code",
        .Title = "Open Code",
        .Category = "UI",
        .Description = "Opens the line of the file that lays out the widget the UI inspector shows, else the line of code "
                       "that drew it, in the code editor that the setting ui.CodeEditor names.",
        .Shortcut = "Ctrl Shift O",
        .Run = [&Inspector](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const TResult<FString> Opened = FUIInspector::OpenCode(Inspector.GetData().ShownFile, Inspector.GetData().ShownLine);
        ENGINE_RETURN_IF_ERROR(Opened);
        return FCommandResult{.Message = Opened.GetValue()};
    },
    });
    static_cast<void>(Registries.Get<MSettings>().Register<FString>(
        {
            .Name = FString(FUIInspector::CodeEditorSetting),
            .Description = "The code editor that opens a widget's line of code: a command line where {File} and {Line} stand for the line",
        },
        FString("code --goto {File}:{Line}")));
    Registries.Get<MCommands>().Register({
        .Id = "ui.style",
        .Title = "Change a Style Token",
        .Category = "UI",
        .Description = "Changes a style token of the UI, such as Accent or FramePadding, until it is reset; the theme stays as it "
                       "is. With a token and no value, puts that token back; with neither, puts every token back.",
        .Inputs =
            {
                {.Name = "token", .Type = "name", .Description = "The token, such as Accent; left out: reset every token"},
                {.Name = "value", .Type = "text", .Description = "The new value, such as #FF66AA, 8, 6 or 3; left out: reset the token"},
            },
        .Run = [&Inspector](const MCommandArguments& Arguments)
    {
        return RunStyle(Inspector, Arguments);
    },
    });
}

TResult<FCommandResult> FUIDeveloper::RunStyle(SUIInspectorPanel& Inspector, const MCommandArguments& Arguments)
{
    MUIContext* const Context = FUIInspector::FindContext();
    if (Context == nullptr)
    {
        return MakeError("Style tokens need a window that draws a UI, and this program has none.");
    }
    FUIInspectorData& Data = Inspector.GetData();
    FUIStyle Style = Context->GetStyle();
    const FString* const Token = Arguments.Find("token");
    const FString* const Value = Arguments.Find("value");
    if (Token == nullptr)
    {
        FUIInspector::ResetTokens(Data, Style);
        Context->SetStyle(Style);
        return FCommandResult{.Message = "Every style token is back to its value."};
    }
    const TOptional<FString> Current = FUIInspector::GetTokenText(Style, *Token);
    if (!Current.IsSet())
    {
        return MakeError("'{}' is no style token. Give a color or size of the style, such as Accent or FramePadding.", *Token);
    }
    if (Value == nullptr)
    {
        FUIInspector::ResetToken(Data, Style, *Token);
        Context->SetStyle(Style);
        return FCommandResult{.Message = FString::Format("{} is back to {}.", *Token, FUIInspector::GetTokenText(Style, *Token).Get(FString()))};
    }
    if (FUIStyle Check = Style; !FUIInspector::SetToken(Check, *Token, *Value))
    {
        return MakeError("'{}' is no value for {}, which is now {}.", *Value, *Token, Current.GetValue());
    }
    FUIInspector::EditToken(Data, Style, *Token, *Value);
    static_cast<void>(FUIInspector::ApplyTokenEdits(Data, Style));
    Context->SetStyle(Style);
    return FCommandResult{.Message = FString::Format("{} is {} until reset; the theme is unchanged.", *Token, FUIInspector::GetTokenText(Style, *Token).Get(FString()))};
}

TResult<FCommandResult> FUIDeveloper::RunPick(MUIPanelRegistry& Panels, SUIInspectorPanel& Inspector)
{
    if (FUIInspector::FindRecorder() == nullptr)
    {
        return MakeError("The UI inspector needs a window that draws a UI, and this program has none.");
    }
    FUIInspectorData& Data = Inspector.GetData();
    Data.bPicking = !Panels.IsOpen(InspectorPanelId) || !Data.bPicking;
    Panels.SetOpen(InspectorPanelId, true);
    return FCommandResult{.Message = Data.bPicking ? "Picking: click any widget, or press Esc." : "Stopped picking."};
}

TResult<FCommandResult> FUIDeveloper::RunInspect(MUIPanelRegistry& Panels, SUIInspectorPanel& Inspector, const MCommandArguments& Arguments)
{
    MUIWidgetRecorder* const Found = FUIInspector::FindRecorder();
    if (Found == nullptr)
    {
        return MakeError("The UI inspector needs a window that draws a UI, and this program has none.");
    }
    MUIWidgetRecorder& Recorder = *Found;
    const FString* const At = Arguments.Find("at");
    if (At == nullptr)
    {
        if (Panels.IsOpen(InspectorPanelId))
        {
            Panels.SetOpen(InspectorPanelId, false);
            return FCommandResult{.Message = "Closed the UI inspector."};
        }
        Panels.SetOpen(InspectorPanelId, true);
        return FCommandResult{.Message = "Opened the UI inspector. Widgets record from the next frame."};
    }

    const TResult<FVector2> Point = ParsePoint(*At);
    ENGINE_RETURN_IF_ERROR(Point);
    if (!Recorder.IsRecording() || Recorder.GetLastFrame().IsEmpty())
    {
        return MakeError("The UI inspector has no frame to look at. Open it with ui.inspect, wait a frame, then ask again.");
    }
    const TArrayView<const FUIWidgetRecord> Widgets = Recorder.GetLastFrame();
    const TArray<int32> Path = FUIInspector::FindPathAt(Widgets, Point.GetValue());
    FUIInspector::Pick(Inspector.GetData(), Widgets, Path);
    if (const FString* const File = Arguments.Find("file"))
    {
        const TResult<void> Written = FFileSystem::WriteTextFile(*File, FUIInspector::DescribePath(Widgets, Path));
        ENGINE_RETURN_IF_ERROR(Written);
    }
    return FCommandResult{.Message = FUIInspector::DescribeWidget(Widgets, Path)};
}

TResult<FVector2> FUIDeveloper::ParsePoint(FStringView Text)
{
    const int32 Comma = Text.FindChar(',');
    const TOptional<float> X = Comma == IndexNone ? TOptional<float>() : Text.Left(Comma).TrimStartAndEnd().ToFloat();
    const TOptional<float> Y = Comma == IndexNone ? TOptional<float>() : Text.RightChop(Comma + 1).TrimStartAndEnd().ToFloat();
    if (!X.IsSet() || !Y.IsSet())
    {
        return MakeError("'{}' is not a point. Give it as x,y in pixels, such as 120,48.", Text);
    }
    return FVector2{X.GetValue(), Y.GetValue()};
}
