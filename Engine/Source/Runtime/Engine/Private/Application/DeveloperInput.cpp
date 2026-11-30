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
        EventFrames.Add(Application.GetFrameCount());
    }
    while (Events.Num() > MaxEvents)
    {
        Events.RemoveAt(0);
        EventFrames.RemoveAt(0);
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

    FUI::SectionLabel("Actions");
    static constexpr FUIColumn ActionColumns[] = {{"", 36.0f}, {"Action"}, {"Type", 56.0f}, {"Value", 96.0f}, {"Bindings"}};
    // The recent events keep a few lines below the actions
    const TArray<FInputActionInfo> ActionInfos = Actions.GetActions();
    const float ActionsHeight = FMath::Min(FUI::GetTableHeight(ActionInfos.Num()), FUI::GetAvailableSize().Y - FUI::Scaled(140.0f));
    if (FUI::BeginTable("Actions", ActionColumns, FMath::Max(ActionsHeight, FUI::Scaled(80.0f))))
    {
        for (const FInputActionInfo& Action : ActionInfos)
        {
            FUI::TableRow();
            FUI::TableColumn();
            if (Action.bActive)
            {
                FUI::Badge("on", EUITone::Ok);
            }
            else
            {
                FUI::Text("off", EUITone::Faint);
            }
            FUI::TableColumn();
            FUI::TextMono(Action.Name);
            FUI::TableColumn();
            FUI::Text(FInputActionSet::GetTypeName(Action.Type), EUITone::Muted);
            FUI::TableColumn();
            switch (Action.Type)
            {
            case EInputValueType::Bool:
                FUI::TextMono(Action.bActive ? "true" : "false");
                break;
            case EInputValueType::Axis1D:
                FUI::TextMono(FString::Format("{:+.2f}", Action.Value.X));
                break;
            case EInputValueType::Axis2D:
                DrawStick(Action.Name, Action.Value);
                FUI::SameLine();
                FUI::TextMono(FString::Format("{:+.2f}, {:+.2f}", Action.Value.X, Action.Value.Y));
                break;
            }
            FUI::TableColumn();
            const FString Bindings = FString::Join(Action.Bindings, ", ");
            FUI::Text(Bindings, EUITone::Muted);
            FUI::Tooltip(FString::Join(Action.Bindings, "\n"));
        }
        FUI::EndTable();
    }

    FUI::SectionLabel("Recent");
    FUI::BeginLog("Events", {0.0f, 0.0f});
    for (int32 Index = 0; Index < Events.Num(); ++Index)
    {
        const FInputActionEvent& Event = Events[Index];
        FUI::LogLine(FString::Format("{:>6}  {} {}", EventFrames[Index], Event.Action, Event.Text), Event.bBlocked ? EUITone::Warning : EUITone::Normal);
    }
    FUI::EndLog(true);
}

void MDeveloperInput::DrawStick(FStringView Id, FVector2 Value)
{
    const FUICanvas Canvas(Id, {FUI::Scaled(18.0f), FUI::Scaled(18.0f)});
    const FVector2 Size = Canvas.GetSize();
    const FUIColors& Colors = FUI::GetStyle().Colors;
    Canvas.StrokeRect({0.0f, 0.0f}, Size, Colors.ControlLine);

    // Forward is up on screen
    const FVector2 Center{Size.X * 0.5f + Value.X * Size.X * 0.4f, Size.Y * 0.5f - Value.Y * Size.Y * 0.4f};
    const float Dot = FUI::Scaled(2.0f);
    Canvas.FillRect(Center - FVector2{Dot, Dot}, Center + FVector2{Dot, Dot}, Colors.Accent);
}

#endif
