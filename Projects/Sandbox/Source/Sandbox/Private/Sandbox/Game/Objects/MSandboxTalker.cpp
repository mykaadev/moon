#include "Sandbox/Game/Objects/MSandboxTalker.h"

#include "Application/Objects/MApplication.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Sandbox/Types/SandboxTalk.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogSandbox("Sandbox");

MSandboxTalker::MSandboxTalker() = default;

MSandboxTalker::~MSandboxTalker() = default;

TResult<void> MSandboxTalker::SetUpInput(MApplication& Application)
{
    static constexpr FStringView Actions[] = {"TalkNext", "TalkBack", "TalkPick"};
    SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
    ENGINE_RETURN_IF_ERROR(Input.RequireActions(Actions));
    NextAction = Input.FindAction("TalkNext");
    BackAction = Input.FindAction("TalkBack");
    PickAction = Input.FindAction("TalkPick");
    return {};
}

void MSandboxTalker::Update(MApplication& Application)
{
    SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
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
    const int32 Picked = Input.WasActionPressed(PickAction) ? Screen->GetFocusedItem() : Screen->GetClickedItem();
    if (Answers.IsValidIndex(Picked))
    {
        Application.GetWorld().FindSubsystem<SFlowsSubsystem>()->Answer(Run, Node, Answers[Picked].Exit);
    }
}

bool MSandboxTalker::FindLine(MApplication& Application)
{
    const SFlowsSubsystem* const Flows = Application.GetWorld().FindSubsystem<SFlowsSubsystem>();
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
                Application.GetSubsystem<SInputSubsystem>().ActivateContext(Context);
                Run = Each->GetId();
                Node = State.Id;
                Line = Say->Line;
                Answers = Flows->GetAnswers(Run, Node);
                LoadScreen(Application, Each->GetPlay().Flow);
            }
            return true;
        }
    }
    return false;
}

void MSandboxTalker::LoadScreen(MApplication& Application, FAssetId Flow)
{
    const FSandboxTalk* const Talk = Application.GetWorld().FindSubsystem<SDataLibrarySubsystem>()->Find<FSandboxTalk>(Flow);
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
        LLogLibrary::Error(LogSandbox, "The screen of a talk cannot load: {}", Loaded.GetError().Message);
        Screen = nullptr;
        return;
    }
    Screen = Loaded.StealValue();
}

void MSandboxTalker::Draw(const WUICanvasWidget& Canvas)
{
    if (Run == 0 || !Screen.IsValid())
    {
        return;
    }
    FWidgetBindings Bindings;
    Bindings.LocalizedTexts.Add("Speaker", FText::FromSource(Speaker, "Talk.Names"));
    Bindings.LocalizedTexts.Add("Line", FText::FromSource(Line, "Talk"));
    TArray<FWidgetBindings>& Items = Bindings.Lists.FindOrAdd("Answers");
    for (const FFlowAnswer& Answer : Answers)
    {
        Items.Emplace().LocalizedTexts.Add("Text", FText::FromSource(Answer.Text, "Talk"));
    }
    Screen->Draw(Canvas, Bindings);
}
