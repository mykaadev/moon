#include "UI/Library/FUIStyles.h"
#include "Application/UI/SDeveloperInput.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"
    #include "UI/MUIContext.h"

// The id of the Input panel
static constexpr FStringView InputPanelId = "Debug.Input";

SDeveloperInput::SDeveloperInput(MApplication& InApplication)
    : Application(InApplication)
{
}

SDeveloperInput::~SDeveloperInput()
{
    ENGINE_CHECKF(!bStarted, "SDeveloperInput::Stop was not called before it was destroyed.");
}

void SDeveloperInput::Start()
{
    Application.GetUI().GetPanels().Register({
        .Id = FString(InputPanelId),
        .Title = "Input",
        .Group = "Debug",
        .Icon = EUIIcon::Play,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            DrawPanel();
        },
    });
    bStarted = true;
}

void SDeveloperInput::Stop()
{
    if (!bStarted)
    {
        return;
    }
    Application.GetUI().GetPanels().Unregister(InputPanelId);
    bStarted = false;
}

void SDeveloperInput::Update()
{
    for (const FInputActionEvent& Event : Application.GetInput().GetActions().GetEvents())
    {
        Events.Add(Event);
    }
    while (Events.Num() > MaxEvents)
    {
        Events.RemoveAt(0);
    }
}

void SDeveloperInput::DrawPanel()
{
    MInput& Input = Application.GetInput();
    const MInputActions& Actions = Input.GetActions();
    if (Input.GetGamepadName().IsEmpty())
    {
        SUI::Text("No gamepad connected.", EUITone::Faint);
    }
    else
    {
        SUI::Text(FString::Format("Gamepad: {}", Input.GetGamepadName()), EUITone::Ok);
    }

    SUI::SectionLabel("Contexts");
    static constexpr FUIColumn ContextColumns[] = {{"On", 32.0f}, {"Context"}, {"Priority", 64.0f}, {"Active when", 0.0f, 1.6f}};
    const TArray<FInputContextInfo> Contexts = Actions.GetContexts();
    if (SUI::BeginTable("Contexts", ContextColumns, SUI::GetTableHeight(Contexts.Num())))
    {
        for (const FInputContextInfo& Context : Contexts)
        {
            SUI::TableRow();
            SUI::TableColumn();
            bool bActive = Context.bActive;
            if (SUI::Checkbox(FString::Format("##{}", Context.Name), bActive))
            {
                if (bActive)
                {
                    (void)Input.ActivateContext(Context.Name);
                }
                else
                {
                    Input.DeactivateContext(Context.Name);
                }
            }
            SUI::Tooltip("Turn the context on or off, to try it");
            SUI::TableColumn();
            SUI::TextMono(Context.Name, Context.bActive ? EUITone::Normal : EUITone::Muted);
            SUI::TableColumn();
            SUI::TextMono(FString::Format("{}", Context.Priority), EUITone::Muted);
            SUI::TableColumn();
            SUI::Text(Context.Description, EUITone::Muted);
        }
        SUI::EndTable();
    }

    // Each two-axis action as a pad, then every other action as a lamp
    SUI::SectionLabel("Actions");
    const TArray<FInputActionInfo> ActionInfos = Actions.GetActions();
    TArray<const FInputActionInfo*> Lamps;
    bool bFirstPad = true;
    for (const FInputActionInfo& Action : ActionInfos)
    {
        if (Action.Type != EInputValueType::Axis2D)
        {
            Lamps.Add(&Action);
            continue;
        }
        if (!bFirstPad)
        {
            SUI::SameLine(14.0f);
        }
        DrawPad(Action);
        bFirstPad = false;
    }

    // Lamp cards fill the width in columns at least 150 px wide
    const float Gap = SUI::Scaled(6.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(150.0f) + Gap)));
    const float LampWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    for (int32 Index = 0; Index < Lamps.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(6.0f);
        }
        DrawLamp(*Lamps[Index], LampWidth);
    }

    // The newest event first: green when an action started, amber when a context blocked it
    SUI::SectionLabel("Recent");
    SUI::BeginLog("Events", {0.0f, 0.0f}, EUILog::Plain);
    for (int32 Index = Events.Num() - 1; Index >= 0; --Index)
    {
        const FInputActionEvent& Event = Events[Index];
        const EUITone Tone = Event.Change == EInputActionChange::Started ? EUITone::Ok : (Event.Change == EInputActionChange::Blocked ? EUITone::Warning : EUITone::Faint);
        SUI::LogLine(FormatEvent(Event), Tone);
    }
    if (Events.IsEmpty())
    {
        SUI::LogLine("Press keys or buttons; what they do shows here.", EUITone::Faint);
    }
    SUI::EndLog(false);
}

void SDeveloperInput::DrawPad(const FInputActionInfo& Action)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Diameter = SUI::Scaled(120.0f);
    const float ColumnWidth = SUI::Scaled(150.0f);
    SUI::BeginGroup();
    {
        const SUICanvas Canvas(Action.Name, {ColumnWidth, Diameter});
        const FVector2 Center{ColumnWidth * 0.5f, Diameter * 0.5f};
        const float Radius = Diameter * 0.5f;
        Canvas.FillCircle(Center, Radius, Colors.Field);
        Canvas.StrokeCircle(Center, Radius, Colors.Line);
        Canvas.Line({Center.X, 0.0f}, {Center.X, Diameter}, Colors.LineSoft);
        Canvas.Line({Center.X - Radius, Center.Y}, {Center.X + Radius, Center.Y}, Colors.LineSoft);

        // Forward is up on the pad
        const float Reach = Radius - SUI::Scaled(7.0f);
        Canvas.FillCircle({Center.X + Action.Value.X * Reach, Center.Y - Action.Value.Y * Reach}, SUI::Scaled(7.0f), Colors.Accent);
    }
    // The label is centered under the pad; Indent takes sizes before scaling
    const FString Label = FString::Format("{} ({:+.2f}, {:+.2f})", Action.Name, Action.Value.X, Action.Value.Y);
    const float LabelIndent = FMath::Max(0.0f, (ColumnWidth - SUI::MeasureText(Label, EUIFont::Mono)) * 0.5f) / SUI::Scaled(1.0f);
    SUI::Indent(LabelIndent);
    SUI::TextMono(Label, EUITone::Muted);
    SUI::Unindent(LabelIndent);
    SUI::EndGroup();
}

void SDeveloperInput::DrawLamp(const FInputActionInfo& Action, float Width)
{
    const FUIStyle& Style = SUI::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const bool bOff = !Action.bInActiveContext;
    const bool bOn = Action.bActive && !bOff;
    const FString State = bOff ? FString("context off")
        : (!bOn ? FString("idle") : (Action.Type == EInputValueType::Axis1D ? FString::Format("{:+.2f}", Action.Value.X) : FString("triggered")));

    const SUICanvas Canvas(FString::Format("Lamp.{}", Action.Name), {Width, SUI::Scaled(40.0f)});
    const FVector2 Size = Canvas.GetSize();
    const FUIChipColors OnColors = FUIStyles::GetChipColors(Style, EUITone::Ok);
    Canvas.FillRect(FVector2::Zero(), Size, bOn ? OnColors.Background : Colors.PanelHeader, SUI::Scaled(4.0f));
    Canvas.StrokeRect(FVector2::Zero(), Size, bOn ? FColor::Lerp(OnColors.Background, OnColors.Text, 0.25f) : Colors.LineSoft, 1.0f, SUI::Scaled(4.0f));
    const float Middle = Size.Y * 0.5f;
    Canvas.FillCircle({SUI::Scaled(15.0f), Middle}, SUI::Scaled(5.0f), bOn ? Colors.Ok : (bOff ? Colors.Line : Colors.TextDim));

    const float StateWidth = SUI::MeasureText(State, EUIFont::MonoSmall);
    const float NameLeft = SUI::Scaled(28.0f);
    {
        const float NameRoom = Size.X - NameLeft - StateWidth - SUI::Scaled(18.0f);
        Canvas.TextInBox({NameLeft, Middle - SUI::GetLineHeight(EUIFont::Text) * 0.5f}, {NameLeft + NameRoom, Size.Y}, Action.Name, bOff ? Colors.TextFaint : Colors.Text);
    }
    const SUIFontScope Small(EUIFont::MonoSmall);
    Canvas.Text({Size.X - StateWidth - SUI::Scaled(10.0f), Middle - SUI::GetLineHeight(EUIFont::MonoSmall) * 0.5f}, State, Colors.TextFaint);
    SUI::Tooltip(FString::Join(Action.Bindings, "\n"));
}

FString SDeveloperInput::FormatEvent(const FInputActionEvent& Event)
{
    switch (Event.Change)
    {
    case EInputActionChange::Started: return FString::Format("{} \xE2\x86\x92 {}", Event.Input, Event.Action);
    case EInputActionChange::Ended:   return FString::Format("{} ended", Event.Action);
    case EInputActionChange::Blocked: return FString::Format("{} \xE2\x86\x92 {} (blocked: {} consumes it)", Event.Input, Event.Action, Event.BlockedBy);
    }
    return Event.Action;
}

#endif
