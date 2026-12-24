#include "AnimationGraphs/MAnimationRun.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Library/FSequencePlays.h"

MAnimationRun::MAnimationRun(FAnimationGraphStateComponent& InState, const FAnimationSet& InSet, MAnimationSets& InSets, const FAnimationNotifyRun& InWhere, int32 InDirection,
    TArray<FNotifyCall>& InCalls, TArray<FAnimatorTold>& InTold)
    : State(InState)
    , Program(*InState.Program)
    , Set(InSet)
    , Sets(InSets)
    , Where(InWhere)
    , Direction(InDirection)
    , Calls(InCalls)
    , Told(InTold)
{
    Rules.Entity = Where.Entity;
    Rules.UsedTriggers = &Used;
}

void MAnimationRun::Step(float StepSeconds)
{
    ++State.Step;
    Rules.Values = State.Values;
    State.Shown = Program.Result != IndexNone ? RunNode(Program.Result, StepSeconds) : FAnimationOutput();

    // What nothing needed in this step starts anew when something needs it again
    for (int32 Index = 0; Index < State.Memories.Num(); ++Index)
    {
        FAnimationMemory& Memory = State.Memories[Index];
        if (Memory.LastRun != State.Step)
        {
            Memory.GoTo = IndexNone;
            Stop(Index);
        }
    }
}

void MAnimationRun::CloseNotifies()
{
    for (FAnimationMemory& Memory : State.Memories)
    {
        if (Memory.bPlays)
        {
            Where.Sequence = Memory.Play.Sequence;
            FSequencePlays::Close(Memory.Play, FAnimationSets::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
        }
    }
}

const FNamedValue* MAnimationRun::FindValue(FStringView Name) const
{
    return Name.IsEmpty() ? nullptr : Rules.FindValue(Name);
}

FAnimationOutput MAnimationRun::RunInput(FStringView Pin)
{
    const FAnimationProgramInput* const Input = Program.Nodes[Node].Inputs.FindByPredicate([Pin](const FAnimationProgramInput& Each) { return Each.Pin == Pin; });
    return Input != nullptr ? RunNode(Input->Node, Seconds) : FAnimationOutput();
}

FAnimationOutput MAnimationRun::RunNode(int32 Index, float Time)
{
    // A node that several others need runs once. Nodes that need each other end here too
    FAnimationMemory& Memory = State.Memories[Index];
    if (Memory.LastRun == State.Step)
    {
        return Memory.Output;
    }
    const int32 OldNode = Node;
    const float OldSeconds = Seconds;
    const bool bOldNew = bNew;
    Node = Index;
    Seconds = Time;
    bNew = Memory.LastRun == 0;
    Memory.LastRun = State.Step;
    Memory.Output = FAnimationOutput();
    FAnimationOutput Out;
    Program.Nodes[Index].Value->Run(*this, Out);
    Memory.Output = Out;
    Node = OldNode;
    Seconds = OldSeconds;
    bNew = bOldNew;
    return Out;
}

void MAnimationRun::Play(FStringView Sequence, float Speed, EAnimationLoop Loop, float Start, FAnimationOutput& Out)
{
    MovePlay(Node, Sequence, Speed, Loop, Start, Seconds);
    Out.Play = Node;
}

void MAnimationRun::MovePlay(int32 Index, FStringView Name, float Speed, EAnimationLoop Loop, float Start, float Time)
{
    FAnimationMemory& Memory = State.Memories[Index];
    const FAnimationSequence* const Sequence = FAnimationSets::FindSequence(Set, Name);
    if (Sequence == nullptr)
    {
        return;
    }
    Memory.Length = Sets.GetLength(*Sequence);
    Memory.Speed = Speed;
    if (Memory.bPlays && Memory.Play.Sequence != Sequence->Name)
    {
        // Another sequence takes the place of the one that plays
        Where.Sequence = Memory.Play.Sequence;
        FSequencePlays::Close(Memory.Play, FAnimationSets::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
        Memory.bPlays = false;
    }
    if (!Memory.bPlays)
    {
        Memory.bPlays = true;
        Memory.Play = FSequencePlays::Start(*Sequence, Memory.Length, Speed < 0.0f);
        if (Start > 0.0f)
        {
            Memory.Play.Time = FMath::Min(Start, Memory.Length);
        }
        Tell(EAnimatorTold::Started, Sequence->Name);
    }

    // A state that is left at the end does not begin another round, and its time to the end is exact
    const bool bLoops = Loop == EAnimationLoop::AsTheSequence ? Sequence->bLoop : Loop == EAnimationLoop::Loop;
    const bool bLeaves = Leaving == Index;
    const float Way = !bLeaves ? Time * Speed : Speed < 0.0f ? -Memory.Play.Time : Memory.Length - Memory.Play.Time;
    Memory.Play.bLoop = bLoops && !bLeaves;
    const int32 Rounds = Memory.Play.Rounds;
    const bool bWasDone = Memory.Play.bDone;
    const FSequencePicture* const Main = FAnimationSets::FindPicture(*Sequence, {}, Direction);
    Where.Sequence = Sequence->Name;
    FSequencePlays::Advance(Memory.Play, *Sequence, Memory.Length, Way, Where, Main != nullptr ? Sets.FindFlipbook(Main->Flipbook) : nullptr, Calls);
    if ((Memory.Play.Rounds != Rounds || Memory.Play.bDone != bWasDone) && !(bLoops && bLeaves))
    {
        Tell(Memory.Play.bDone ? EAnimatorTold::Completed : EAnimatorTold::Looped, Sequence->Name);
    }
}

void MAnimationRun::Stop(int32 Index)
{
    FAnimationMemory& Memory = State.Memories[Index];
    if (Memory.LastRun == 0)
    {
        return;
    }
    if (Memory.bPlays)
    {
        Where.Sequence = Memory.Play.Sequence;
        FSequencePlays::Close(Memory.Play, FAnimationSets::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
    }
    if (Program.Nodes[Index].bMachine && Memory.Choice != IndexNone)
    {
        Tell(EAnimatorTold::StateLeft, Program.Nodes[Memory.Choice].Name);
    }
    const int32 GoTo = Memory.GoTo;
    Memory = FAnimationMemory();
    Memory.GoTo = GoTo;
}

void MAnimationRun::StopInside(int32 Holder)
{
    for (int32 Index = Holder + 1; Index < Program.Nodes[Holder].End; ++Index)
    {
        Stop(Index);
    }
}

TOptional<float> MAnimationRun::GetLeft(int32 Index) const
{
    // A sequence that the set does not have is over at once
    const FAnimationMemory& Memory = State.Memories[Index];
    if (!Memory.bPlays || Memory.Play.bDone || Memory.Length <= 0.0f)
    {
        return 0.0f;
    }
    if (Memory.Speed == 0.0f)
    {
        return {};
    }
    return (Memory.Speed > 0.0f ? Memory.Length - Memory.Play.Time : Memory.Play.Time) / FMath::Abs(Memory.Speed);
}

void MAnimationRun::Tell(EAnimatorTold What, const FString& Name)
{
    FAnimatorTold& Added = Told.Emplace();
    Added.Entity = Where.Entity;
    Added.Name = Name;
    Added.What = What;
}
