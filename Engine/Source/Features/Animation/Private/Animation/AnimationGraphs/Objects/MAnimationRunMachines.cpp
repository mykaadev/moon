#include "Animation/AnimationGraphs/Objects/MAnimationRun.h"

#include "Conditions/Libraries/LConditionsLibrary.h"

void MAnimationRun::RunMachine(FAnimationOutput& Out)
{
    const int32 Machine = Node;
    const FAnimationProgramNode& Info = Program.Nodes[Machine];
    FAnimationMemory& Memory = State.Memories[Machine];
    TArray<int32> Passed;
    if (Memory.GoTo != IndexNone)
    {
        // Code asked for a state
        FWay Way;
        Way.State = Memory.GoTo;
        Memory.GoTo = IndexNone;
        Enter(Machine, Way, IndexNone, 0.0f);
        Passed.Add(Way.State);
    }
    else if (Memory.Choice == IndexNone)
    {
        const FWay Way = Info.Entry != IndexNone ? FindWayAlong(Program.Nodes[Info.Entry].Arrows, false, IndexNone, Seconds, Passed, 0) : FWay();
        if (Way.State == IndexNone)
        {
            return;
        }
        Enter(Machine, Way, IndexNone, 0.0f);
        Passed.Add(Way.State);
    }

    // A state can lead on at once. Each one is entered at most once in a step, so this ends
    float Left = Seconds;
    for (;;)
    {
        const FWay Way = FindWay(Machine, Left, Passed);
        if (Way.State == IndexNone)
        {
            break;
        }
        int32 Now = IndexNone;
        if (Way.Wait > 0.0f)
        {
            // It plays to its very end, unless it goes on while the next state comes
            const int32 Result = Program.Nodes[Memory.Choice].Result;
            Leaving = Way.bToTheEnd && Result != IndexNone ? State.Memories[Result].Output.Play : IndexNone;
            FAnimationOutput Shown = RunState(Machine, Way.Wait);
            MixFade(Machine, Way.Wait, Shown);
            Now = Shown.Pose;
            Memory.OldShare = Shown.Share;
            Leaving = IndexNone;
            Left = LMathLibrary::Max(Left - Way.Wait, 0.0f);
        }
        if (Passed.IsEmpty() && Way.State != Memory.Choice)
        {
            Passed.Add(Memory.Choice);
        }
        Enter(Machine, Way, Now, Seconds - Left);
        Passed.Add(Way.State);
    }
    Out = RunState(Machine, Left);
}

void MAnimationRun::LookAtState(int32 Machine)
{
    float& Time = State.Values[CAnimationGraphStateComponent::StateTime].Number.X;
    float& Left = State.Values[CAnimationGraphStateComponent::StateLeft].Number.X;
    if (Machine == IndexNone || State.Memories[Machine].Choice == IndexNone)
    {
        Time = 0.0f;
        Left = LMathLibrary::MaxFloat;
        return;
    }
    const FAnimationMemory& Memory = State.Memories[Machine];
    const int32 Result = Program.Nodes[Memory.Choice].Result;

    // The end of a state is that of the sequence that it shows, and one that shows nothing is over at once. A state that did not run yet has none
    const FAnimationMemory* const Shown = Result != IndexNone && State.Memories[Result].LastRun != 0 ? &State.Memories[Result] : nullptr;
    const TOptional<float> Ends = Memory.Passing != IndexNone || Shown == nullptr ? TOptional<float>()
        : Shown->Output.Play != IndexNone                                              ? GetLeft(Shown->Output.Play)
                                                                                       : TOptional<float>(0.0f);
    Time = Memory.Time;
    Left = Ends.Get(LMathLibrary::MaxFloat);
}

MAnimationRun::FWay MAnimationRun::FindWay(int32 Machine, float Time, const TArray<int32>& Passed)
{
    LookAtState(Machine);
    const FAnimationMemory& Memory = State.Memories[Machine];
    const FWay Own = FindWayAlong(Program.Nodes[Memory.Choice].Arrows, true, Memory.Choice, Time, Passed, 0);
    return Own.State != IndexNone ? Own : FindWayAlong(Program.Nodes[Machine].Arrows, true, Memory.Choice, Time, Passed, 0);
}

MAnimationRun::FWay MAnimationRun::FindWayAlong(const TArray<int32>& Arrows, bool bNeedsRule, int32 Current, float Time, const TArray<int32>& Passed, int32 Depth)
{
    for (const int32 Index : Arrows)
    {
        const FAnimationProgramArrow& Arrow = Program.Arrows[Index];
        const FAnimationArrow& Value = *Arrow.Value;
        const FAnimationProgramNode& Target = Program.Nodes[Arrow.To];

        // A way between states that says nothing is not ready, so it is never taken
        const bool bStillNeedsRule = bNeedsRule && Value.Rules.IsEmpty() && !Value.bAtEnd && (Target.Conduit == nullptr || Target.Conduit->Rules.IsEmpty());
        if (bStillNeedsRule && Target.Conduit == nullptr)
        {
            continue;
        }
        const float Blend = State.Mesh.IsValid() ? Value.Blend : 0.0f;
        const float Ends = State.Values[CAnimationGraphStateComponent::StateLeft].Number.X - Blend;
        if (Value.bAtEnd && Ends > Time)
        {
            continue;
        }
        if (Depth == 0)
        {
            Used.SetNum(0);
        }
        const int32 UsedBefore = Used.Num();
        FWay Way;
        if (LConditionsLibrary::AreTrue(Value.Rules, Rules))
        {
            if (Target.Conduit == nullptr)
            {
                // From Any State, the state that is active does not start again by itself
                const bool bAgain = Arrow.To == Current && Arrow.From != Current && !Value.bMayRestart;
                Way.State = Target.bState && !bAgain && !Passed.Contains(Arrow.To) ? Arrow.To : IndexNone;
            }
            else if (Depth < Program.Nodes.Num() && LConditionsLibrary::AreTrue(Target.Conduit->Rules, Rules))
            {
                // A conduit counts only when a way leads on from it
                Way = FindWayAlong(Target.Arrows, bStillNeedsRule, Current, Time, Passed, Depth + 1);
            }
        }
        if (Way.State != IndexNone)
        {
            Way.Arrow = Index;
            Way.Wait = Value.bAtEnd ? LMathLibrary::Max(Way.Wait, Ends) : Way.Wait;
            Way.Blend = LMathLibrary::Max(Way.Blend, Blend);
            Way.bToTheEnd = Way.Blend <= 0.0f;
            Way.Between = Way.Between == IndexNone && !Value.Between.IsEmpty() ? Index : Way.Between;
            if (Depth == 0)
            {
                for (const int32 Trigger : Used)
                {
                    State.Values[Trigger].Number.X = 0.0f;
                }
            }
            return Way;
        }
        Used.SetNum(UsedBefore);
    }
    return {};
}

void MAnimationRun::Enter(int32 Machine, const FWay& Way, int32 Now, float Late)
{
    FAnimationMemory& Memory = State.Memories[Machine];
    const int32 OldPose = Memory.OldPose;
    const float OldShare = Memory.OldShare;
    FPoseFade Fade = MoveTemp(Memory.Fade);
    if (Memory.Choice != IndexNone)
    {
        // What the machine plays itself is a sequence between two states
        const int32 Old = Memory.Choice;
        StopInside(Old);
        Stop(Machine);
        Memory.LastRun = State.Step;
    }
    Memory.Fade = MoveTemp(Fade);
    Memory.OldPose = OldPose;
    Memory.OldShare = OldShare;
    StartFade(Machine, Way.Blend, Now != IndexNone ? State.Steps : State.Before, Now != IndexNone ? Now : OldPose, Late);
    Memory.Choice = Way.State;
    Memory.Passing = Way.Between;
    Memory.Arrow = Way.Arrow;
    Memory.Time = 0.0f;
    Tell(EAnimatorTold::StateEntered, Program.Nodes[Way.State].Name);
}

FAnimationOutput MAnimationRun::RunState(int32 Machine, float Time)
{
    FAnimationMemory& Memory = State.Memories[Machine];
    Memory.Time += Time;
    if (Memory.Passing != IndexNone)
    {
        const FString& Between = Program.Arrows[Memory.Passing].Value->Between;
        MovePlay(Machine, Between, 1.0f, EAnimationLoop::Once, 0.0f, 0.0f);
        const TOptional<float> Left = GetLeft(Machine);
        if (Left.IsSet() && *Left > Time)
        {
            MovePlay(Machine, Between, 1.0f, EAnimationLoop::Once, 0.0f, Time);
            FAnimationOutput Out;
            Show(Machine, Out);
            return Out;
        }

        // It is over within the step, and the state goes on with the rest of it
        const float Rest = Left.IsSet() ? *Left : 0.0f;
        MovePlay(Machine, Between, 1.0f, EAnimationLoop::Once, 0.0f, Rest);
        StartFade(Machine, Program.Arrows[Memory.Passing].Value->Blend, State.Before, Memory.OldPose, Rest);
        Time = LMathLibrary::Max(Time - Rest, 0.0f);
        Memory.Passing = IndexNone;
        Memory.bPlays = false;
    }
    const int32 Result = Program.Nodes[Memory.Choice].Result;
    if (Result == IndexNone)
    {
        return {};
    }
    return RunNode(Result, Time);
}
