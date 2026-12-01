#include "Application/DeveloperInput.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Application.h"
    #include "UI/UI.h"
    #include "UI/UICanvas.h"
    #include "UI/UIContext.h"

// The id of the Input panel
static constexpr FStringView InputPanelId = "Debug.Input";

MDeveloperInput::MDeveloperInput(MApplication& InApplication)
    : Application(InApplication)
{
}

MDeveloperInput::~MDeveloperInput()
{
    ENGINE_CHECKF(!bStarted, "MDeveloperInput::Stop was not called before it was destroyed.");
}

void MDeveloperInput::Start()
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

void MDeveloperInput::Stop()
{
    if (!bStarted)
    {
        return;
    }
    Application.GetUI().GetPanels().Unregister(InputPanelId);
    bStarted = false;
}

void MDeveloperInput::Update()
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

void MDeveloperInput::DrawPanel()
{
    MInput& Input = Application.GetInput();
    const MInputActions& Actions = Input.GetActions();
    if (Input.GetGamepadName().IsEmpty())
    {
        FUI::Text("No gamepad connected.", EUITone::Faint);
    }
    else
    {
        FUI::Text(FString::Format("Gamepad: {}", Input.GetGamepadName()), EUITone::Ok);
    }

    FUI::SectionLabel("Contexts");
    static constexpr FUIColumn ContextColumns[] = {{"On", 32.0f}, {"Context"}, {"Priority", 64.0f}, {"Active when", 0.0f, 1.6f}};
    const TArray<FInputContextInfo> Contexts = Actions.GetContexts();
    if (FUI::BeginTable("Contexts", ContextColumns, FUI::GetTableHeight(Contexts.Num())))
    {
        for (const FInputContextInfo& Context : Contexts)
        {
            FUI::TableRow();
            FUI::TableColumn();
            bool bActive = Context.bActive;
            if (FUI::Checkbox(FString::Format("##{}", Context.Name), bActive))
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
            FUI::Tooltip("Turn the context on or off, to try it");
            FUI::TableColumn();
            FUI::TextMono(Context.Name, Context.bActive ? EUITone::Normal : EUITone::Muted);
            FUI::TableColumn();
            FUI::TextMono(FString::Format("{}", Context.Priority), EUITone::Muted);
            FUI::TableColumn();
            FUI::Text(Context.Description, EUITone::Muted);
        }
        FUI::EndTable();
    }

    // Each two-axis action as a pad, then every other action as a lamp
    FUI::SectionLabel("Actions");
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
            FUI::SameLine(14.0f);
        }
        DrawPad(Action);
        bFirstPad = false;
    }

    // Lamp cards fill the width in columns at least 150 px wide
    const float Gap = FUI::Scaled(6.0f);
    const float Available = FUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (FUI::Scaled(150.0f) + Gap)));
    const float LampWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    for (int32 Index = 0; Index < Lamps.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            FUI::SameLine(6.0f);
        }
        DrawLamp(*Lamps[Index], LampWidth);
    }

    // The newest event first: green when an action started, amber when a context blocked it
    FUI::SectionLabel("Recent");
    FUI::BeginLog("Events", {0.0f, 0.0f}, EUILog::Plain);
    for (int32 Index = Events.Num() - 1; Index >= 0; --Index)
    {
        const FInputActionEvent& Event = Events[Index];
        const EUITone Tone = Event.Change == EInputActionChange::Started ? EUITone::Ok : (Event.Change == EInputActionChange::Blocked ? EUITone::Warning : EUITone::Faint);
        FUI::LogLine(FormatEvent(Event), Tone);
    }
    if (Events.IsEmpty())
    {
        FUI::LogLine("Press keys or buttons; what they do shows here.", EUITone::Faint);
    }
    FUI::EndLog(false);
}

void MDeveloperInput::DrawPad(const FInputActionInfo& Action)
{
    const FUIColors& Colors = FUI::GetStyle().Colors;
    const float Diameter = FUI::Scaled(120.0f);
    const float ColumnWidth = FUI::Scaled(150.0f);
    FUI::BeginGroup();
    {
        const FUICanvas Canvas(Action.Name, {ColumnWidth, Diameter});
        const FVector2 Center{ColumnWidth * 0.5f, Diameter * 0.5f};
        const float Radius = Diameter * 0.5f;
        Canvas.FillCircle(Center, Radius, Colors.Field);
        Canvas.StrokeCircle(Center, Radius, Colors.Line);
        Canvas.Line({Center.X, 0.0f}, {Center.X, Diameter}, Colors.LineSoft);
        Canvas.Line({Center.X - Radius, Center.Y}, {Center.X + Radius, Center.Y}, Colors.LineSoft);

        // Forward is up on the pad
        const float Reach = Radius - FUI::Scaled(7.0f);
        Canvas.FillCircle({Center.X + Action.Value.X * Reach, Center.Y - Action.Value.Y * Reach}, FUI::Scaled(7.0f), Colors.Accent);
    }
    // The label is centered under the pad; Indent takes sizes before scaling
    const FString Label = FString::Format("{} ({:+.2f}, {:+.2f})", Action.Name, Action.Value.X, Action.Value.Y);
    const float LabelIndent = FMath::Max(0.0f, (ColumnWidth - FUI::MeasureText(Label, EUIFont::Mono)) * 0.5f) / FUI::Scaled(1.0f);
    FUI::Indent(LabelIndent);
    FUI::TextMono(Label, EUITone::Muted);
    FUI::Unindent(LabelIndent);
    FUI::EndGroup();
}

void MDeveloperInput::DrawLamp(const FInputActionInfo& Action, float Width)
{
    const FUIStyle& Style = FUI::GetStyle();
    const FUIColors& Colors = Style.Colors;
    const bool bOff = !Action.bInActiveContext;
    const bool bOn = Action.bActive && !bOff;
    const FString State = bOff ? FString("context off")
        : (!bOn ? FString("idle") : (Action.Type == EInputValueType::Axis1D ? FString::Format("{:+.2f}", Action.Value.X) : FString("triggered")));

    const FUICanvas Canvas(FString::Format("Lamp.{}", Action.Name), {Width, FUI::Scaled(40.0f)});
    const FVector2 Size = Canvas.GetSize();
    const FUIChipColors OnColors = Style.GetChipColors(EUITone::Ok);
    Canvas.FillRect(FVector2::Zero(), Size, bOn ? OnColors.Background : Colors.PanelHeader, FUI::Scaled(4.0f));
    Canvas.StrokeRect(FVector2::Zero(), Size, bOn ? FColor::Lerp(OnColors.Background, OnColors.Text, 0.25f) : Colors.LineSoft, 1.0f, FUI::Scaled(4.0f));
    const float Middle = Size.Y * 0.5f;
    Canvas.FillCircle({FUI::Scaled(15.0f), Middle}, FUI::Scaled(5.0f), bOn ? Colors.Ok : (bOff ? Colors.Line : Colors.TextDim));

    const float StateWidth = FUI::MeasureText(State, EUIFont::MonoSmall);
    const float NameLeft = FUI::Scaled(28.0f);
    {
        const float NameRoom = Size.X - NameLeft - StateWidth - FUI::Scaled(18.0f);
        Canvas.TextInBox({NameLeft, Middle - FUI::GetLineHeight(EUIFont::Text) * 0.5f}, {NameLeft + NameRoom, Size.Y}, Action.Name, bOff ? Colors.TextFaint : Colors.Text);
    }
    const FUIFontScope Small(EUIFont::MonoSmall);
    Canvas.Text({Size.X - StateWidth - FUI::Scaled(10.0f), Middle - FUI::GetLineHeight(EUIFont::MonoSmall) * 0.5f}, State, Colors.TextFaint);
    FUI::Tooltip(FString::Join(Action.Bindings, "\n"));
}

FString MDeveloperInput::FormatEvent(const FInputActionEvent& Event)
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
