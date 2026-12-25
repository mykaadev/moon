#include "Game/MSandboxTalker.h"

#include "Application/MApplication.h"
#include "Data/SandboxTalk.h"
#include "DataFiles/MDataLibrary.h"
#include "Flows/MFlows.h"
#include "GameUI/MWidgetScreen.h"
#include "Input/MInput.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSandbox("Sandbox");

/** The most answers that the screen has buttons for */
static constexpr int32 MostAnswers = 4;

MSandboxTalker::MSandboxTalker() = default;

MSandboxTalker::~MSandboxTalker() = default;

TResult<void> MSandboxTalker::SetUpInput(MApplication& Application)
{
    static constexpr FStringView Actions[] = {"TalkNext", "TalkBack", "TalkPick"};
    MInput& Input = Application.GetSubsystem<MInput>();
    ENGINE_RETURN_IF_ERROR(Input.RequireActions(Actions));
    NextAction = Input.FindAction("TalkNext");
    BackAction = Input.FindAction("TalkBack");
    PickAction = Input.FindAction("TalkPick");
    return {};
}

void MSandboxTalker::Update(MApplication& Application)
{
    MInput& Input = Application.GetSubsystem<MInput>();
    if (!FindLine(Application))
    {
        if (Run != 0)
        {
            Input.DeactivateContext(Context);
            Run = 0;
        }
        return;
    }
    if (!Screen.IsValid())
    {
        return;
    }
    if (Input.WasActionPressed(NextAction))
    {
        Screen->MoveFocus(1);
    }
    if (Input.WasActionPressed(BackAction))
    {
        Screen->MoveFocus(-1);
    }
    const FString Picked = Input.WasActionPressed(PickAction) ? Screen->GetFocusedButton() : Screen->GetClickedButton();
    for (int32 Index = 0; Index < Answers.Num(); ++Index)
    {
        if (Picked == FString::Format("Answer{}", Index))
        {
            Application.GetWorld().FindSubsystem<MFlows>()->Answer(Run, Node, Answers[Index].Exit);
            return;
        }
    }
}

bool MSandboxTalker::FindLine(MApplication& Application)
{
    const MFlows* const Flows = Application.GetWorld().FindSubsystem<MFlows>();
    if (Flows == nullptr)
    {
        return false;
    }
    for (const MFlowRun* const Each : Flows->GetRuns())
    {
        for (const FFlowNodeState& State : Each->GetNodes())
        {
            const FFlowNode* const Found = State.bActive ? Each->GetFlow().Nodes.FindByPredicate([&State](const FFlowNode& Other) { return Other.Id == State.Id; }) : nullptr;
            const FSandboxSayStep* const Say = Found != nullptr ? Found->Value.Find<FSandboxSayStep>() : nullptr;
            if (Say == nullptr)
            {
                continue;
            }
            if (Run != Each->GetId() || Node != State.Id)
            {
                Application.GetSubsystem<MInput>().ActivateContext(Context);
                Run = Each->GetId();
                Node = State.Id;
                Line = Say->Line;
                Answers = Flows->GetAnswers(Run, Node);
                Answers.SetNum(FMath::Min(Answers.Num(), MostAnswers));
                LoadScreen(Application, Each->GetPlay().Flow);
            }
            return true;
        }
    }
    return false;
}

void MSandboxTalker::LoadScreen(MApplication& Application, FAssetId Flow)
{
    const FSandboxTalk* const Talk = Application.GetWorld().FindSubsystem<MDataLibrary>()->Find<FSandboxTalk>(Flow);
    if (Talk == nullptr)
    {
        return;
    }
    Speaker = Talk->Speaker;
    if (ScreenId == Talk->Screen)
    {
        return;
    }
    ScreenId = Talk->Screen;
    TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application, ScreenId);
    if (Loaded.IsError())
    {
        FLog::Error(LogSandbox, "The screen of a talk cannot load: {}", Loaded.GetError().Message);
        Screen = nullptr;
        return;
    }
    Screen = Loaded.StealValue();
}

void MSandboxTalker::Draw(const SUICanvas& Canvas)
{
    if (Run == 0 || !Screen.IsValid())
    {
        return;
    }
    FWidgetBindings Bindings;
    Bindings.LocalizedTexts.Add("Speaker", FText::FromSource(Speaker, "Talk.Names"));
    Bindings.LocalizedTexts.Add("Line", FText::FromSource(Line, "Talk"));
    for (int32 Index = 0; Index < MostAnswers; ++Index)
    {
        const bool bHas = Index < Answers.Num();
        Bindings.Flags.Add(FString::Format("Has{}", Index), bHas);
        Bindings.LocalizedTexts.Add(FString::Format("Answer{}", Index), bHas ? FText::FromSource(Answers[Index].Text, "Talk") : FText());
    }
    Screen->Draw(Canvas, Bindings);
}
