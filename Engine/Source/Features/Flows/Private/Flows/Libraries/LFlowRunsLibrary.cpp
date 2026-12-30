#include "Flows/Libraries/LFlowRunsLibrary.h"

#include "Flows/Libraries/LFlowTextLibrary.h"
#include "Flows/Types/FlowSteps.h"

void LFlowRunsLibrary::Begin(MFlowRun& Run, const FListener& Listener)
{
    const FFlowNode* const Start = Run.Flow.Nodes.FindByPredicate([](const FFlowNode& Node) { return Node.Value.Find<FFlowStartStep>() != nullptr; });
    if (Start == nullptr)
    {
        Run.Warn("It has no Start, so nothing runs.");
        Run.bOver = true;
        return;
    }
    TArray<FWay> Ways;
    Ways.Emplace().Node = Start->Id;
    Go(Run, MoveTemp(Ways), Listener);
}

void LFlowRunsLibrary::Advance(MFlowRun& Run, float DeltaTime, const FListener& Listener)
{
    // An answer that a step gives now is for the next step of time
    const TArray<FFlowOutput> Answers = MoveTemp(Run.Answers);
    Run.Answers.SetNum(0);
    Run.Steps = 0;
    Run.Age += DeltaTime;
    for (const FString& Id : GetActive(Run))
    {
        const FFlowNodeState* const State = FindNode(Run, Id);
        if (Run.bOver || State == nullptr || !State->bActive)
        {
            continue;
        }
        EditNode(Run, Id).Time += DeltaTime;
        TArray<FWay> Next;
        const int32 Answer = Answers.IndexOfByPredicate([&Id](const FFlowOutput& Each) { return Each.Name == Id; });
        if (Answer != IndexNone)
        {
            Run.Exits = {Answers[Answer].Text};
            Leave(Run, Id, Next, Listener);
        }
        else
        {
            Update(Run, Id, false, Next, Listener);
        }
        Go(Run, MoveTemp(Next), Listener);
    }
}

void LFlowRunsLibrary::Skip(MFlowRun& Run, const FListener& Listener)
{
    // A node that it comes to a second time plays on, so that a circle of steps ends
    Run.Steps = 0;
    TArray<FString> Skipped;
    bool bSkips = true;
    while (bSkips && !Run.bOver)
    {
        bSkips = false;
        for (const FString& Id : GetActive(Run))
        {
            const FFlowStep* const Step = FindStep(Run, Id);
            const FFlowNodeState* const State = FindNode(Run, Id);
            const FString Pin = Step != nullptr ? FString(Step->GetSkipExit()) : FString();
            if (Run.bOver || State == nullptr || !State->bActive || Pin.IsEmpty() || Skipped.Contains(Id))
            {
                continue;
            }
            Skipped.Add(Id);
            bSkips = true;
            With(Run, Id, [&Run](const FFlowStep& Each) { Each.Settle(Run); });
            Run.Exits = {Pin};
            TArray<FWay> Next;
            Leave(Run, Id, Next, Listener);
            Go(Run, MoveTemp(Next), Listener);
        }
    }
}

bool LFlowRunsLibrary::Jump(MFlowRun& Run, FStringView Id, const FListener& Listener)
{
    const TArray<const FGraphLink*> Links = FindWay(Run, Id);
    if (Links.IsEmpty())
    {
        return false;
    }

    // What the run did so far does not count
    EndSteps(Run);
    Run.Nodes.Clear();
    Run.Answers.Clear();
    Run.ResetValues();
    Run.Steps = 0;
    TArray<FWay> Ways;
    for (const FGraphLink* const Link : Links)
    {
        if (Link->To == Id)
        {
            FWay& Way = Ways.Emplace();
            Way.Node = Link->To;
            Way.Link = Link->Id;
        }
        FFlowNodeState& State = EditNode(Run, Link->From);
        State.Exit = Link->Out;
        if (State.Count == 0)
        {
            State.Count = 1;
            With(Run, Link->From, [&Run](const FFlowStep& Step) { Step.Settle(Run); });
        }
    }
    Go(Run, MoveTemp(Ways), Listener);
    return true;
}

TArray<const FGraphLink*> LFlowRunsLibrary::FindWay(const MFlowRun& Run, FStringView Id)
{
    // From the start on, the link that led to each node first is on the shortest way to it
    TArray<const FGraphLink*> First;
    TArray<FStringView> Seen;
    if (const FFlowNode* const Start = Run.Flow.Nodes.FindByPredicate([](const FFlowNode& Node) { return Node.Value.Find<FFlowStartStep>() != nullptr; }))
    {
        Seen.Add(Start->Id);
    }
    for (int32 Index = 0; Index < Seen.Num(); ++Index)
    {
        for (const FGraphLink& Link : Run.Flow.Links)
        {
            if (Link.From == Seen[Index] && Link.In == "Execute" && !Seen.Contains(Link.To) && FindStep(Run, Link.To) != nullptr)
            {
                Seen.Add(Link.To);
                First.Add(&Link);
            }
        }
    }

    // Back from the node. A Wait for All needs each of its lines
    TArray<const FGraphLink*> Back;
    TArray<FStringView> Wanted = {Id};
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        const FFlowNode* const Node = Run.Flow.Nodes.FindByPredicate([&Wanted, Index](const FFlowNode& Each) { return Each.Id == Wanted[Index]; });
        const bool bJoins = Node != nullptr && Node->Value.Find<FFlowWaitForAllStep>() != nullptr;
        for (const FGraphLink& Link : Run.Flow.Links)
        {
            const bool bComes = Link.To == Wanted[Index] && Link.In == "Execute" && Seen.Contains(Link.From);
            if (bComes && (bJoins || First.Contains(&Link)))
            {
                Back.Add(&Link);
                Wanted.AddUnique(Link.From);
            }
        }
    }

    // Each step finds the world as those before left it
    TArray<const FGraphLink*> Way;
    for (const FStringView Each : Seen)
    {
        for (const FGraphLink* const Link : Back)
        {
            if (Link->From == Each)
            {
                Way.Add(Link);
            }
        }
    }
    return Way;
}

void LFlowRunsLibrary::EndSteps(MFlowRun& Run)
{
    for (const FString& Id : GetActive(Run))
    {
        With(Run, Id, [&Run](const FFlowStep& Step) { Step.End(Run); });
        EditNode(Run, Id).bActive = false;
    }
}

void LFlowRunsLibrary::Restore(MFlowRun& Run, const FFlowState& State)
{
    Run.Signals = State.Signals;
    Run.Ending = State.Ending;
    for (const FFlowNodeState& Node : State.Nodes)
    {
        const FFlowStep* const Step = FindStep(Run, Node.Id);
        if (Step == nullptr)
        {
            continue;
        }
        Run.Nodes.Add(Node);
        if (!Node.bActive && !Node.Exit.IsEmpty())
        {
            With(Run, Node.Id, [&Run](const FFlowStep& Each) { Each.Settle(Run); });
        }
    }

    // After the steps, which change values too. A value that the flow no longer has, or of another kind now, keeps its start
    for (const FFlowOutput& Value : State.Values)
    {
        (void)Run.SetValue(Value.Name, Value.Text);
    }
    const bool bWasActive = State.Nodes.ContainsByPredicate([](const FFlowNodeState& Node) { return Node.bActive; });
    if (GetActive(Run).IsEmpty())
    {
        Run.bOver = true;
        if (bWasActive)
        {
            Run.Warn("The step that a save was at is gone, so the flow ends.");
        }
    }
}

FFlowState LFlowRunsLibrary::Save(const MFlowRun& Run)
{
    FFlowState State;
    State.Flow = Run.Play.Flow;
    State.Name = Run.Play.Name;
    State.Ending = Run.Ending;
    State.Nodes = Run.Nodes;
    State.Signals = Run.Signals;
    for (const FNamedValue& Value : Run.Values)
    {
        FFlowOutput& Saved = State.Values.Emplace();
        Saved.Name = Value.Name;
        Saved.Text = Value.ToText();
    }
    return State;
}

const FFlowStep* LFlowRunsLibrary::FindStep(const MFlowRun& Run, FStringView Id)
{
    const FFlowNode* const Node = Run.Flow.Nodes.FindByPredicate([Id](const FFlowNode& Each) { return Each.Id == Id; });
    return Node != nullptr ? Node->Value.Get() : nullptr;
}

const FFlowNodeState* LFlowRunsLibrary::FindNode(const MFlowRun& Run, FStringView Id)
{
    return Run.Nodes.FindByPredicate([Id](const FFlowNodeState& Each) { return Each.Id == Id; });
}

FFlowNodeState& LFlowRunsLibrary::EditNode(MFlowRun& Run, FStringView Id)
{
    FFlowNodeState* const Found = Run.Nodes.FindByPredicate([Id](const FFlowNodeState& Each) { return Each.Id == Id; });
    if (Found != nullptr)
    {
        return *Found;
    }
    FFlowNodeState& Added = Run.Nodes.Emplace();
    Added.Id = FString(Id);
    return Added;
}

void LFlowRunsLibrary::AskGiver(MFlowRun& Run, FStringView Id)
{
    // A step that runs has nothing to do in Give, so it keeps what it gave when it ran
    if (Run.Asked.Contains(Id))
    {
        return;
    }
    Run.Asked.Add(FString(Id));
    With(Run, Id, [&Run](const FFlowStep& Each) { Each.Give(Run); });
    (void)Run.Asked.Pop();
}

bool LFlowRunsLibrary::IsGiver(const FFlowStep& Step)
{
    FGraphNodeDesc Desc;
    Step.Describe(Desc);
    return !Desc.Pins.ContainsByPredicate([](const FGraphPin& Pin) { return Pin.bRuns; });
}

void LFlowRunsLibrary::With(MFlowRun& Run, FStringView Id, const TFunction<void(const FFlowStep&)>& Work)
{
    const FString Before = Run.Node;
    Run.Node = FString(Id);
    if (const FFlowStep* const Step = FindStep(Run, Run.Node))
    {
        Work(*Step);
    }
    Run.Node = Before;
}

void LFlowRunsLibrary::Go(MFlowRun& Run, TArray<FWay> Ways, const FListener& Listener)
{
    for (int32 Index = 0; Index < Ways.Num() && !Run.bOver; ++Index)
    {
        if (++Run.Steps > MFlowRun::MostSteps)
        {
            Run.Warn(FString::Format("It came to {} steps at once, so it stops here. Put a Delay into the circle.", MFlowRun::MostSteps));
            Run.bOver = true;
            return;
        }
        const FWay Way = Ways[Index];
        Come(Run, Way, Ways, Listener);
    }
    Run.bOver = Run.bOver || GetActive(Run).IsEmpty();
}

void LFlowRunsLibrary::Come(MFlowRun& Run, const FWay& Way, TArray<FWay>& Next, const FListener& Listener)
{
    if (FindStep(Run, Way.Node) == nullptr)
    {
        Run.Warn(FString::Format("No module has the type of the node '{}', so the flow does not go on there.", Way.Node));
        return;
    }
    FFlowNodeState& State = EditNode(Run, Way.Node);
    if (State.bActive)
    {
        State.Arrived.AddUnique(Way.Link);
        With(Run, Way.Node, [&Run](const FFlowStep& Step) { Step.Arrive(Run); });
        Leave(Run, Way.Node, Next, Listener);
        return;
    }
    State.bActive = true;
    State.Time = 0.0f;
    ++State.Count;
    State.Arrived = {Way.Link};
    FFlowEvent Event;
    Event.Run = &Run;
    Event.Node = Way.Node;
    Event.Step = FindStep(Run, Way.Node);
    Listener(Event, false);
    if (!Run.bOver)
    {
        Update(Run, Way.Node, true, Next, Listener);
    }
}

void LFlowRunsLibrary::Update(MFlowRun& Run, FStringView Id, bool bFirst, TArray<FWay>& Next, const FListener& Listener)
{
    Run.bFirst = bFirst;
    With(Run, Id, [&Run](const FFlowStep& Step) { Step.Update(Run); });
    Run.bFirst = false;
    Leave(Run, Id, Next, Listener);
}

void LFlowRunsLibrary::Leave(MFlowRun& Run, FStringView Id, TArray<FWay>& Next, const FListener& Listener)
{
    const TArray<FString> Exits = MoveTemp(Run.Exits);
    TArray<FString> Pins = MoveTemp(Run.Fired);
    Run.Exits.SetNum(0);
    Run.Fired.SetNum(0);
    if (!Exits.IsEmpty() || Run.bOver)
    {
        With(Run, Id, [&Run](const FFlowStep& Step) { Step.End(Run); });

        // The one that was left last is at the end, so that a save makes the world in that order
        FFlowNodeState State = EditNode(Run, Id);
        State.bActive = false;
        State.Exit = Exits.IsEmpty() ? FString() : Exits[0];
        State.Arrived.SetNum(0);
        Run.Nodes.RemoveAll([Id](const FFlowNodeState& Each) { return Each.Id == Id; });
        Run.Nodes.Add(MoveTemp(State));
        Pins.Append(Exits);
        FFlowEvent Event;
        Event.Run = &Run;
        Event.Node = FString(Id);
        Event.Step = FindStep(Run, Id);
        Event.Exit = Exits.IsEmpty() ? FString() : Exits[0];
        Listener(Event, true);
    }
    for (const FString& Pin : Pins)
    {
        for (const FGraphLink& Link : Run.Flow.Links)
        {
            if (Link.From == Id && Link.Out == Pin)
            {
                FWay& Way = Next.Emplace();
                Way.Node = Link.To;
                Way.Link = Link.Id;
            }
        }
    }
}

TArray<FString> LFlowRunsLibrary::GetActive(const MFlowRun& Run)
{
    TArray<FString> Active;
    for (const FFlowNodeState& State : Run.Nodes)
    {
        if (State.bActive)
        {
            Active.Add(State.Id);
        }
    }
    return Active;
}
