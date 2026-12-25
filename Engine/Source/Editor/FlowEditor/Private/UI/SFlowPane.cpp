#include "UI/SFlowPane.h"

#include "Data/FFlowPaneData.h"
#include "EditorContext/MEditorContext.h"
#include "Flows/MFlows.h"
#include "Library/FFlowPane.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"
#include "World/MWorld.h"

// The part of the width where the fields of the values start
static constexpr float LabelShare = 0.42f;

SFlowPane::SFlowPane(FFlowPaneData& InData, MEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void SFlowPane::Draw(FVector2 Size)
{
    SUI::BeginRegion("FlowPane", Size, true);
    const MFlowRun* const Run = FFlowPane::FindRun(Data, Editor);
    if (Run == nullptr)
    {
        SUI::TextInFont("Now", EUIFont::Strong);
        SUI::TextWrapped(Editor.IsPlaying() ? "This flow does not run now. The World Settings of the scene start it, or another flow or code does."
                                            : "Play the game to see here where the flow is, what each step waits for, and to answer or skip it.",
            EUITone::Muted);
        SUI::EndRegion();
        return;
    }
    MFlows& Flows = *Editor.GetShownWorld().FindSubsystem<MFlows>();
    DrawBar(Flows, *Run);
    DrawSteps(Flows, *Run);
    DrawValues(*Run);
    DrawSignal(Flows);
    SUI::EndRegion();
}

void SFlowPane::DrawBar(MFlows& Flows, const MFlowRun& Run)
{
    SUI::AlignToFields();
    SUI::Icon(EUIIcon::Play);
    SUI::SameLine();
    const MEntity Entity = Run.GetEntity();
    SUI::TextInFont(Entity.IsValid() ? FString(Entity.GetName()) : FString("Running"), EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight() * 2.0f + SUI::GetItemSpacing().X);
    if (SUI::IconButton(EUIIcon::SkipForward, "Skip\nGoes to the next step that needs a player, as if all before were over"))
    {
        (void)Flows.Skip(Run.GetId());
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Square, "Stop\nEnds the flow where it is"))
    {
        Flows.Stop(Run.GetId());
    }
    if (Data.Runs.Num() < 2)
    {
        return;
    }
    SUI::SectionLabel("Runs");
    for (const int32 Id : Data.Runs)
    {
        const MFlowRun* const Each = Flows.Find(Id);
        const FString About = Each != nullptr && Each->GetEntity().IsValid() ? FString(Each->GetEntity().GetName()) : FString("Run");
        if (SUI::NavItem(EUIIcon::Play, FString::Format("{} ({})", About, Id), Id == Data.Run))
        {
            Data.Run = Id;
        }
    }
}

void SFlowPane::DrawSteps(MFlows& Flows, const MFlowRun& Run)
{
    SUI::Space();
    SUI::SectionLabel("Now");
    bool bAny = false;
    for (const FFlowNodeState& State : Run.GetNodes())
    {
        if (!State.bActive)
        {
            continue;
        }
        bAny = true;
        const SUIIdScope Scope(State.Id);
        SUI::TextInFont(Run.GetTitle(State.Id), EUIFont::Strong, EUITone::Warning);
        if (const FString Waits = Flows.Explain(Run.GetId(), State.Id); !Waits.IsEmpty())
        {
            SUI::TextWrapped(Waits, EUITone::Muted);
        }
        for (const FFlowAnswer& Answer : Flows.GetAnswers(Run.GetId(), State.Id))
        {
            const SUIIdScope AnswerScope(Answer.Exit);
            if (SUI::WideButton(Answer.Text.IsEmpty() ? Answer.Exit : Answer.Text))
            {
                Flows.Answer(Run.GetId(), State.Id, Answer.Exit);
            }
        }
    }
    if (!bAny)
    {
        SUI::TextWrapped(Run.IsOver() ? "It is over." : "It waits until another flow of its channel is over.", EUITone::Muted);
    }
}

void SFlowPane::DrawValues(const MFlowRun& Run)
{
    const TArrayView<const FNamedValue> Values = Run.GetConditionRun().Values;
    if (Values.IsEmpty())
    {
        return;
    }
    SUI::Space();
    SUI::SectionLabel("Values");
    for (const FNamedValue& Value : Values)
    {
        const float Width = SUI::GetAvailableSize().X;
        SUI::TextClipped(Value.Name, Width * LabelShare);
        SUI::SameLine();
        SUI::TextMono(Value.ToText(), EUITone::Muted);
    }
}

void SFlowPane::DrawSignal(MFlows& Flows)
{
    SUI::Space();
    SUI::SectionLabel("Send a Signal");
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    SUI::TextField("Signal", Data.Signal, "Name, then Enter");
    if (SUI::WasEntered() && !Data.Signal.IsEmpty())
    {
        Flows.Send(Data.Signal);
        Data.Signal = FString();
    }
}
