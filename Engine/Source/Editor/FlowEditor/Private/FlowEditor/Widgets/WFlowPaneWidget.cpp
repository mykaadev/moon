#include "FlowEditor/Widgets/WFlowPaneWidget.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "FlowEditor/Libraries/LFlowPaneLibrary.h"
#include "FlowEditor/Types/FFlowPaneData.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "World/Objects/MWorld.h"

// The part of the width where the fields of the values start
static constexpr float LabelShare = 0.42f;

WFlowPaneWidget::WFlowPaneWidget(FFlowPaneData& InData, IEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void WFlowPaneWidget::Draw(FVector2 Size)
{
    LUILibrary::BeginRegion("FlowPane", Size, true);
    const MFlowRun* const Run = LFlowPaneLibrary::FindRun(Data, Editor);
    if (Run == nullptr)
    {
        LUILibrary::TextInFont("Now", EUIFont::Strong);
        LUILibrary::TextWrapped(Editor.IsPlaying() ? "This flow does not run now. The World Settings of the scene start it, or another flow or code does."
                                            : "Play the game to see here where the flow is, what each step waits for, and to answer or skip it.",
            EUITone::Muted);
        LUILibrary::EndRegion();
        return;
    }
    SFlowsSubsystem& Flows = *Editor.GetShownWorld().FindSubsystem<SFlowsSubsystem>();
    DrawBar(Flows, *Run);
    DrawSteps(Flows, *Run);
    DrawValues(*Run);
    DrawSignal(Flows);
    LUILibrary::EndRegion();
}

void WFlowPaneWidget::DrawBar(SFlowsSubsystem& Flows, const MFlowRun& Run)
{
    LUILibrary::AlignToFields();
    LUILibrary::Icon(EUIIcon::Play);
    LUILibrary::SameLine();
    const FEntity Entity = Run.GetEntity();
    LUILibrary::TextInFont(Entity.IsValid() ? FString(Entity.GetName()) : FString("Running"), EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetFieldHeight() * 2.0f + LUILibrary::GetItemSpacing().X);
    if (LUILibrary::IconButton(EUIIcon::SkipForward, "Skip\nGoes to the next step that needs a player, as if all before were over"))
    {
        (void)Flows.Skip(Run.GetId());
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Square, "Stop\nEnds the flow where it is"))
    {
        Flows.Stop(Run.GetId());
    }
    if (Data.Runs.Num() < 2)
    {
        return;
    }
    LUILibrary::SectionLabel("Runs");
    for (const int32 Id : Data.Runs)
    {
        const MFlowRun* const Each = Flows.Find(Id);
        const FString About = Each != nullptr && Each->GetEntity().IsValid() ? FString(Each->GetEntity().GetName()) : FString("Run");
        if (LUILibrary::NavItem(EUIIcon::Play, FString::Format("{} ({})", About, Id), Id == Data.Run))
        {
            Data.Run = Id;
        }
    }
}

void WFlowPaneWidget::DrawSteps(SFlowsSubsystem& Flows, const MFlowRun& Run)
{
    LUILibrary::Space();
    LUILibrary::SectionLabel("Now");
    bool bAny = false;
    for (const FFlowNodeState& State : Run.GetNodes())
    {
        if (!State.bActive)
        {
            continue;
        }
        bAny = true;
        const MUIIdScope Scope(State.Id);
        LUILibrary::TextInFont(Run.GetTitle(State.Id), EUIFont::Strong, EUITone::Warning);
        if (const FString Waits = Flows.Explain(Run.GetId(), State.Id); !Waits.IsEmpty())
        {
            LUILibrary::TextWrapped(Waits, EUITone::Muted);
        }
        for (const FFlowAnswer& Answer : Flows.GetAnswers(Run.GetId(), State.Id))
        {
            const MUIIdScope AnswerScope(Answer.Exit);
            if (LUILibrary::WideButton(Answer.Text.IsEmpty() ? Answer.Exit : Answer.Text))
            {
                Flows.Answer(Run.GetId(), State.Id, Answer.Exit);
            }
        }
    }
    if (!bAny)
    {
        LUILibrary::TextWrapped(Run.IsOver() ? "It is over." : "It waits until another flow of its channel is over.", EUITone::Muted);
    }
}

void WFlowPaneWidget::DrawValues(const MFlowRun& Run)
{
    const TArrayView<const FNamedValue> Values = Run.GetConditionRun().Values;
    if (Values.IsEmpty())
    {
        return;
    }
    LUILibrary::Space();
    LUILibrary::SectionLabel("Values");
    for (const FNamedValue& Value : Values)
    {
        const float Width = LUILibrary::GetAvailableSize().X;
        LUILibrary::TextClipped(Value.Name, Width * LabelShare);
        LUILibrary::SameLine();
        LUILibrary::TextMono(Value.ToText(), EUITone::Muted);
    }
}

void WFlowPaneWidget::DrawSignal(SFlowsSubsystem& Flows)
{
    LUILibrary::Space();
    LUILibrary::SectionLabel("Send a Signal");
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    LUILibrary::TextField("Signal", Data.Signal, "Name, then Enter");
    if (LUILibrary::WasEntered() && !Data.Signal.IsEmpty())
    {
        Flows.Send(Data.Signal);
        Data.Signal = FString();
    }
}
