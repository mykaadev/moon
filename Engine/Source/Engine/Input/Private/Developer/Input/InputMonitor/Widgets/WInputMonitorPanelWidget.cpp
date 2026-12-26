#include "Input/InputMonitor/Widgets/WInputMonitorPanelWidget.h"

#include "Input/InputMonitor/Libraries/LInputMonitorLibrary.h"
#include "Input/InputMonitor/Subsystems/SInputMonitorToolSubsystem.h"
#include "Input/Objects/MInputActions.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

WInputMonitorPanelWidget::WInputMonitorPanelWidget(SInputMonitorToolSubsystem& InTool)
    : Tool(InTool)
{
}

void WInputMonitorPanelWidget::Draw()
{
    const SInputSubsystem& Input = Tool.GetInput();
    if (Input.GetGamepadName().IsEmpty())
    {
        LUILibrary::Text("No gamepad connected.", EUITone::Faint);
    }
    else
    {
        LUILibrary::Text(FString::Format("Gamepad: {}", Input.GetGamepadName()), EUITone::Ok);
    }

    DrawContexts();
    DrawActions();
    DrawEvents();
}

void WInputMonitorPanelWidget::DrawContexts()
{
    LUILibrary::SectionLabel("Contexts");
    static constexpr FUIColumn Columns[] = {{"On", 32.0f}, {"Context"}, {"Priority", 64.0f}, {"Active when", 0.0f, 1.6f}};
    const TArray<FInputContextInfo> Contexts = Tool.GetInput().GetActions().GetContexts();
    if (LUILibrary::BeginTable("Contexts", Columns, LUILibrary::GetTableHeight(Contexts.Num())))
    {
        for (const FInputContextInfo& Context : Contexts)
        {
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            bool bActive = Context.bActive;
            if (LUILibrary::Checkbox(FString::Format("##{}", Context.Name), bActive))
            {
                LInputMonitorLibrary::SetContextActive(Tool.GetInput(), Context.Name, bActive);
            }
            LUILibrary::Tooltip("Turn the context on or off, to try it");
            LUILibrary::TableColumn();
            LUILibrary::TextMono(Context.Name, Context.bActive ? EUITone::Normal : EUITone::Muted);
            LUILibrary::TableColumn();
            LUILibrary::TextMono(FString::Format("{}", Context.Priority), EUITone::Muted);
            LUILibrary::TableColumn();
            LUILibrary::Text(Context.Description, EUITone::Muted);
        }
        LUILibrary::EndTable();
    }
}

void WInputMonitorPanelWidget::DrawActions()
{
    LUILibrary::SectionLabel("Actions");
    const FInputMonitorActions Sorted = LInputMonitorLibrary::GetActions(Tool.GetInput());
    for (int32 Index = 0; Index < Sorted.Pads.Num(); ++Index)
    {
        if (Index > 0)
        {
            LUILibrary::SameLine(14.0f);
        }
        DrawPad(Sorted.Pads[Index]);
    }

    // Lamp cards fill the width in columns at least 150 px wide
    const float Gap = LUILibrary::Scaled(6.0f);
    const float Available = LUILibrary::GetAvailableSize().X;
    const int32 Columns = LMathLibrary::Max(1, static_cast<int32>((Available + Gap) / (LUILibrary::Scaled(150.0f) + Gap)));
    const float LampWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    for (int32 Index = 0; Index < Sorted.Lamps.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            LUILibrary::SameLine(6.0f);
        }
        DrawLamp(Sorted.Lamps[Index], LampWidth);
    }
}

void WInputMonitorPanelWidget::DrawEvents()
{
    // The newest event first: green when an action started, amber when a context blocked it
    LUILibrary::SectionLabel("Recent");
    LUILibrary::BeginLog("Events", FVector2(0.0f, 0.0f), EUILog::Plain);
    for (int32 Index = Tool.GetData().Events.Num() - 1; Index >= 0; --Index)
    {
        const FInputActionEvent& Event = Tool.GetData().Events[Index];
        const EUITone Tone = Event.Change == EInputActionChange::Started ? EUITone::Ok : (Event.Change == EInputActionChange::Blocked ? EUITone::Warning : EUITone::Faint);
        LUILibrary::LogLine(LInputMonitorLibrary::FormatEvent(Event), Tone);
    }
    if (Tool.GetData().Events.IsEmpty())
    {
        LUILibrary::LogLine("Press a key or a button to see its actions.", EUITone::Faint);
    }
    LUILibrary::EndLog(false);
}

void WInputMonitorPanelWidget::DrawPad(const FInputActionInfo& Action)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Diameter = LUILibrary::Scaled(120.0f);
    const float ColumnWidth = LUILibrary::Scaled(150.0f);
    LUILibrary::BeginGroup();
    {
        const WUICanvasWidget Canvas(Action.Name, FVector2(ColumnWidth, Diameter));
        const FVector2 Center = FVector2(ColumnWidth * 0.5f, Diameter * 0.5f);
        const float Radius = Diameter * 0.5f;
        Canvas.FillCircle(Center, Radius, Colors.Field);
        Canvas.StrokeCircle(Center, Radius, Colors.Line);
        Canvas.Line(FVector2(Center.X, 0.0f), FVector2(Center.X, Diameter), Colors.LineSoft);
        Canvas.Line(FVector2(Center.X - Radius, Center.Y), FVector2(Center.X + Radius, Center.Y), Colors.LineSoft);

        // Forward is up on the pad
        const float Reach = Radius - LUILibrary::Scaled(7.0f);
        Canvas.FillCircle(FVector2(Center.X + Action.Value.X * Reach, Center.Y - Action.Value.Y * Reach), LUILibrary::Scaled(7.0f), Colors.Accent);
    }
    // The label is centered under the pad; Indent takes sizes before scaling
    const FString Label = FString::Format("{} ({:+.2f}, {:+.2f})", Action.Name, Action.Value.X, Action.Value.Y);
    const float LabelIndent = LMathLibrary::Max(0.0f, (ColumnWidth - LUILibrary::MeasureText(Label, EUIFont::Mono)) * 0.5f) / LUILibrary::Scaled(1.0f);
    LUILibrary::Indent(LabelIndent);
    LUILibrary::TextMono(Label, EUITone::Muted);
    LUILibrary::Unindent(LabelIndent);
    LUILibrary::EndGroup();
}

void WInputMonitorPanelWidget::DrawLamp(const FInputActionInfo& Action, float Width)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const bool bOff = !Action.bInActiveContext;
    const bool bOn = Action.bActive && !bOff;
    FString State("idle");
    if (bOff)
    {
        State = FString("context off");
    }
    else if (bOn)
    {
        State = LInputMonitorLibrary::FormatValue(Action);
    }

    const WUICanvasWidget Canvas(FString::Format("Lamp.{}", Action.Name), FVector2(Width, LUILibrary::Scaled(40.0f)));
    const FVector2 Size = Canvas.GetSize();
    const FUIChipColors OnColors = LUIStylesLibrary::GetChipColors(Style, EUITone::Ok);
    Canvas.FillRect(FVector2::Zero(), Size, bOn ? OnColors.Background : Colors.PanelHeader, LUILibrary::Scaled(4.0f));
    Canvas.StrokeRect(FVector2::Zero(), Size, bOn ? FColor::Lerp(OnColors.Background, OnColors.Text, 0.25f) : Colors.LineSoft, 1.0f, LUILibrary::Scaled(4.0f));
    const float Middle = Size.Y * 0.5f;
    Canvas.FillCircle(FVector2(LUILibrary::Scaled(15.0f), Middle), LUILibrary::Scaled(5.0f), bOn ? Colors.Ok : (bOff ? Colors.Line : Colors.TextDim));

    const float StateWidth = LUILibrary::MeasureText(State, EUIFont::MonoSmall);
    const float NameLeft = LUILibrary::Scaled(28.0f);
    {
        const float NameRoom = Size.X - NameLeft - StateWidth - LUILibrary::Scaled(18.0f);
        Canvas.TextInBox(FVector2(NameLeft, Middle - LUILibrary::GetLineHeight(EUIFont::Text) * 0.5f),
            FVector2(NameLeft + NameRoom, Size.Y), Action.Name, bOff ? Colors.TextFaint : Colors.Text);
    }
    const MUIFontScope Small(EUIFont::MonoSmall);
    Canvas.Text(FVector2(Size.X - StateWidth - LUILibrary::Scaled(10.0f),
        Middle - LUILibrary::GetLineHeight(EUIFont::MonoSmall) * 0.5f), State, Colors.TextFaint);
    LUILibrary::Tooltip(FString::Join(Action.Bindings, "\n"));
}
