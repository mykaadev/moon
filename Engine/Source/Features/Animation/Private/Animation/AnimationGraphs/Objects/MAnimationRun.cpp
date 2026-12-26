#include "Animation/AnimationGraphs/Objects/MAnimationRun.h"

#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/Animators/Libraries/LSequencePlaysLibrary.h"
#include "Animation/Poses/Libraries/LPoseStepsLibrary.h"
#include "Animation/Poses/Types/FSequenceClip.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Conditions/Libraries/LConditionsLibrary.h"
#include "Core/Math/Types/FRandomStream.h"

// How long the recipe of what goes can be. A longer one stands still from there on, so a graph that changes all the time costs no more
static constexpr int32 MostFadeSteps = 24;

// How long a clip can be and still be only a pose, in seconds. Programs save a single frame as one or two of them
static constexpr float LongestStill = 0.05f;

MAnimationRun::MAnimationRun(CAnimationGraphStateComponent& InState, const FAnimationSet& InSet, SAnimationSetsSubsystem& InSets, const FAnimationNotifyRun& InWhere, int32 InDirection,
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
    Rules.Known = &State.Known;
}

void MAnimationRun::Step(float StepSeconds)
{
    ++State.Step;
    Swap(State.Before, State.Steps);
    State.Steps.SetNum(0);
    Rules.Values = State.Values;
    for (const FString& Name : State.Cancelled)
    {
        Tell(EAnimatorTold::OverCancelled, Name);
    }
    State.Cancelled.SetNum(0);
    State.Shown = Program.Result != IndexNone ? RunNode(Program.Result, StepSeconds) : FAnimationOutput();

    // Then what does not show, as by now all that does ran. That can leave more
    bUnseen = true;
    for (int32 Index = 0; Index < Unseen.Num(); ++Index)
    {
        const FLeft Left = Unseen[Index];
        (void)RunNode(Left.Node, Left.Seconds);
    }
    for (const int32 Index : Held)
    {
        Hold(Index);
    }
    bUnseen = false;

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
    for (int32 Slot = 0; Slot < State.Overs.Num(); ++Slot)
    {
        if (!State.Overs[Slot].Sequence.IsEmpty() && State.Memories[Program.Nodes.Num() + Slot].LastRun != State.Step)
        {
            EndOver(Slot, EAnimatorTold::OverCancelled);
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
            LSequencePlaysLibrary::Close(Memory.Play, LAnimationSetsLibrary::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
        }
    }
}

const FNamedValue* MAnimationRun::FindValue(FStringView Name) const
{
    return Name.IsEmpty() ? nullptr : Rules.FindValue(Name);
}

const FAnimationProgramInput* MAnimationRun::FindInput(FStringView Pin) const
{
    return Program.Nodes[Node].Inputs.FindByPredicate([Pin](const FAnimationProgramInput& Each) { return Each.Pin == Pin; });
}

float MAnimationRun::GetInputTime(int32 Index) const
{
    // A state that begins within a step has less time than what it uses from a level above
    int32 Level = Node;
    while (Level != IndexNone && Program.Nodes[Level].Holder != Program.Nodes[Index].Holder)
    {
        Level = Program.Nodes[Level].Holder;
    }
    return Level == Node || Level == IndexNone ? Seconds : State.Memories[Level].Seconds;
}

bool MAnimationRun::AreTrue(TArrayView<const TAnyOf<FCondition>> Conditions)
{
    const int32 Holder = Program.Nodes[Node].Holder;
    LookAtState(Holder != IndexNone ? Program.Nodes[Holder].Holder : IndexNone);
    return LConditionsLibrary::AreTrue(Conditions, Rules);
}

float MAnimationRun::TakeRandom()
{
    return FRandomStream(FRandomStream(State.Seed + static_cast<uint64>(State.Draws++)).NextUInt64()).Fraction();
}

FAnimationOutput MAnimationRun::RunInput(FStringView Pin)
{
    const FAnimationProgramInput* const Input = FindInput(Pin);
    return Input != nullptr ? RunNode(Input->Node, GetInputTime(Input->Node)) : FAnimationOutput();
}

void MAnimationRun::LeaveInput(FStringView Pin, bool bGoesOn)
{
    const FAnimationProgramInput* const Input = FindInput(Pin);
    if (Input == nullptr)
    {
        return;
    }
    if (!bGoesOn)
    {
        Held.Add(Input->Node);
        return;
    }
    FLeft& Added = Unseen.Emplace();
    Added.Node = Input->Node;
    Added.Seconds = GetInputTime(Input->Node);
}

bool MAnimationRun::EndRound(FStringView Pin)
{
    const FAnimationProgramInput* const Input = FindInput(Pin);
    if (Input == nullptr)
    {
        return true;
    }
    const FAnimationMemory& Given = State.Memories[Input->Node];
    if (Given.LastRun == 0 || Given.LastRun == State.Step)
    {
        return false;
    }

    // A state that is left at the end of the round shows nothing more after it
    const int32 Shown = Given.Output.Play;
    const TOptional<float> Left = Shown != IndexNone ? GetLeft(Shown) : TOptional<float>(0.0f);
    if (!Left.IsSet() || *Left > Seconds || (Shown != IndexNone && Shown == Leaving))
    {
        return false;
    }
    const int32 OldLeaving = Leaving;
    Leaving = Shown;
    (void)RunNode(Input->Node, *Left);
    Leaving = OldLeaving;
    StopAll(Input->Node);
    Seconds = LMathLibrary::Max(Seconds - *Left, 0.0f);
    return true;
}

bool MAnimationRun::RunOver(FAnimationOutput& Out, float Blend)
{
    const int32 Slot = Program.Nodes[Node].Slot;
    int32& Shown = State.Memories[Node].Choice;
    const auto StartChange = [this, Slot, Blend] { StartBlend(Slot != IndexNone ? State.Overs[Slot].How.Blend.Get(Blend) : Blend); };
    const auto EndShown = [&Shown, &StartChange]
    {
        if (Shown != IndexNone)
        {
            Shown = IndexNone;
            StartChange();
        }
        return false;
    };
    if (Slot == IndexNone || State.Overs[Slot].Sequence.IsEmpty())
    {
        return EndShown();
    }

    // Several nodes can show one slot, which moves on once
    FAnimationOver& Over = State.Overs[Slot];
    const int32 Place = Program.Nodes.Num() + Slot;
    FAnimationMemory& Memory = State.Memories[Place];
    if (Memory.LastRun != State.Step)
    {
        if (Over.bStarts)
        {
            Stop(Place);
            Over.bStarts = false;
        }
        Memory.LastRun = State.Step;
        MovePlay(Place, Over.Sequence, Over.How.Speed, Over.How.Loop, Over.How.Start, Seconds);
        if (Memory.bPlays && Memory.Play.bDone && Over.How.bHold)
        {
            if (!Over.bHeld)
            {
                Over.bHeld = true;
                Tell(EAnimatorTold::OverCompleted, Over.Sequence);
            }
        }
        else if (!Memory.bPlays || Memory.Play.bDone)
        {
            EndOver(Slot, Memory.bPlays ? EAnimatorTold::OverCompleted : EAnimatorTold::OverCancelled);
            return EndShown();
        }
    }
    if (Shown != Over.Number)
    {
        Shown = Over.Number;
        StartChange();
    }
    Show(Place, Out);
    return true;
}

void MAnimationRun::StartBlend(float Length)
{
    StartFade(Node, Length, State.Before, State.Memories[Node].OldPose, 0.0f);
}

void MAnimationRun::StartFade(int32 Index, float Length, const TArray<FPoseStep>& From, int32 Place, float Late)
{
    // A node that is new and did not show anything on the way has nothing to go from
    FPoseFade& Fade = State.Memories[Index].Fade;
    const bool bShowed = From.IsValidIndex(Place);
    if (Length <= 0.0f || !State.Mesh.IsValid() || (!bShowed && bNew))
    {
        Fade = FPoseFade();
        return;
    }
    if (Fade.bNew)
    {
        // What showed last goes, not what the node only passed through in this step
        Fade.Length = Length;
        return;
    }

    // What went when this begins stands still from now on, so two changes in a row do not jump
    const bool bInterrupts = Fade.Length > 0.0f;
    TArray<FPoseStep> Steps;
    if (bShowed)
    {
        (void)LPoseStepsLibrary::Copy(From, Place, Steps);
    }
    if (bShowed && (bInterrupts || Steps.Num() > MostFadeSteps))
    {
        TArray<FTransform> Nodes;
        LPoseStepsLibrary::Work(Steps, Steps.Num() - 1, *State.Mesh, Nodes);
        Steps.SetNum(0);
        FPoseStep& Still = Steps.Emplace();
        Still.Kind = EPoseStep::Held;
        Still.Held = MakeShared<TArray<FTransform>>(MoveTemp(Nodes));
    }
    Fade.Steps = MoveTemp(Steps);
    Fade.Share = bShowed ? State.Memories[Index].OldShare : 0.0f;
    Fade.Length = Length;
    Fade.Passed = 0.0f;
    Fade.Late = Late;
    Fade.bNew = true;
}

void MAnimationRun::MixFade(int32 Index, float Time, FAnimationOutput& Out)
{
    FPoseFade& Fade = State.Memories[Index].Fade;
    if (Fade.Length <= 0.0f)
    {
        return;
    }
    const float Moved = LMathLibrary::Max(Time - Fade.Late, 0.0f);
    Fade.Late = 0.0f;
    Fade.bNew = false;
    Fade.Passed += Moved;
    if (Fade.Passed >= Fade.Length)
    {
        Fade = FPoseFade();
        return;
    }
    LPoseStepsLibrary::Move(Fade.Steps, Moved);
    const int32 Old = !Fade.Steps.IsEmpty() ? LPoseStepsLibrary::Copy(Fade.Steps, Fade.Steps.Num() - 1, State.Steps) : IndexNone;
    const float Passed = Fade.Passed / Fade.Length;
    const float Share = Passed * Passed * (3.0f - 2.0f * Passed);
    Out.Share = LMathLibrary::Lerp(Fade.Share, Out.Pose != IndexNone ? Out.Share : 0.0f, Share);
    Out.Pose = Mix(Old, Out.Pose, Share);
}

int32 MAnimationRun::Mix(int32 First, int32 Second, float Share, int32 Bone, bool bKeepAim)
{
    if (First == IndexNone || Second == IndexNone || First == Second)
    {
        return First != IndexNone ? First : Second;
    }
    return LPoseStepsLibrary::Mix(State.Steps, First, Second, Share, Bone, bKeepAim);
}

int32 MAnimationRun::FindBone(FStringView Name) const
{
    return State.Mesh.IsValid() && !Name.IsEmpty() ? State.Mesh->Nodes.IndexOfByPredicate([Name](const FMeshNode& Each) { return Each.Name == Name; }) : IndexNone;
}

FVector MAnimationRun::ToModel(const FVector& Place) const
{
    return Where.Entity.IsValid() ? Where.Entity.ComputeWorldTransform().InverseTransformPosition(Place) : Place;
}

void MAnimationRun::Show(int32 Place, FAnimationOutput& Out)
{
    Out.Play = Place;
    const FAnimationMemory& Memory = State.Memories[Place];
    const FAnimationSequence* const Sequence = State.Mesh.IsValid() && Memory.bPlays ? LAnimationSetsLibrary::FindSequence(Set, Memory.Play.Sequence) : nullptr;
    if (Sequence != nullptr)
    {
        Out.Pose = AddClip(*Sequence, Memory.Play.Time, Memory.Length, Memory.Speed, Memory.Play.bLoop);
    }
}

int32 MAnimationRun::AddClip(const FAnimationSequence& Sequence, float Time, float Length, float Speed, bool bLoop)
{
    const TSharedPtr<const FSequenceClip> Clip = State.Mesh.IsValid() ? Sets.FindClip(Set, Sequence, State.Mesh) : nullptr;
    if (!Clip.IsValid())
    {
        return IndexNone;
    }
    FPoseStep& Step = State.Steps.Emplace();
    Step.Clip = Clip;
    Step.Time = Time;
    Step.Length = Length;
    Step.Speed = Speed;
    Step.bLoop = bLoop;
    return State.Steps.Num() - 1;
}

void MAnimationRun::PlayTogether(const TArray<FString>& Sequences, const TArray<float>& Shares, float Speed, EAnimationLoop Loop, FAnimationOutput& Out)
{
    // The one with the most share leads. The one that led does so until another has clearly more, so two halves do not take turns
    FAnimationMemory& Memory = State.Memories[Node];
    TArray<const FAnimationSequence*> Known;
    int32 Leader = IndexNone;
    bool bLeaderStill = false;
    float All = 0.0f;
    float Length = 0.0f;
    for (int32 Index = 0; Index < Sequences.Num(); ++Index)
    {
        const FAnimationSequence* const Sequence = Shares[Index] > 0.0f ? LAnimationSetsLibrary::FindSequence(Set, Sequences[Index]) : nullptr;
        Known.Add(Sequence);
        if (Sequence == nullptr)
        {
            continue;
        }

        // A still pose has no pace of its own, so the others keep theirs beside it
        const float Own = Sets.GetLength(Set, *Sequence);
        const bool bStill = Own <= LongestStill;
        if (!bStill)
        {
            All += Shares[Index];
            Length += Shares[Index] * Own;
        }
        const bool bLeads = Leader == IndexNone || (bLeaderStill && !bStill) || (bLeaderStill == bStill && Shares[Index] > Shares[Leader]);
        Leader = bLeads ? Index : Leader;
        bLeaderStill = bLeads ? bStill : bLeaderStill;
    }
    if (Leader == IndexNone)
    {
        return;
    }
    const int32 Before = Memory.bPlays ? Sequences.IndexOfByPredicate([&Memory](const FString& Name) { return Name == Memory.Play.Sequence; }) : IndexNone;
    const bool bStays = Before != IndexNone && Known[Before] != nullptr && Shares[Before] > Shares[Leader] - 0.1f && (Sets.GetLength(Set, *Known[Before]) <= LongestStill) == bLeaderStill;
    Leader = bStays ? Before : Leader;
    Length = All > 0.0f ? Length / All : 0.0f;

    // One that takes the lead goes on at the same part of the round
    const float Whole = Sets.GetLength(Set, *Known[Leader]);
    const float Part = Memory.bPlays && Memory.Length > 0.0f ? Memory.Play.Time / Memory.Length : 0.0f;
    MovePlay(Node, Known[Leader]->Name, Length > 0.0f ? Speed * Whole / Length : Speed, Loop, Part * Whole, Seconds);
    Out.Play = Node;
    const float Now = Memory.Length > 0.0f ? Memory.Play.Time / Memory.Length : 0.0f;
    float Added = 0.0f;
    for (int32 Index = 0; Index < Known.Num(); ++Index)
    {
        if (Known[Index] == nullptr)
        {
            continue;
        }
        const float Own = Sets.GetLength(Set, *Known[Index]);
        const int32 Pose = AddClip(*Known[Index], Now * Own, Own, Length > 0.0f ? Speed * Own / Length : Speed, Memory.Play.bLoop);
        Added += Pose != IndexNone ? Shares[Index] : 0.0f;
        Out.Pose = Mix(Out.Pose, Pose, Added > 0.0f ? Shares[Index] / Added : 0.0f);
    }
}

void MAnimationRun::EndOver(int32 Slot, EAnimatorTold How)
{
    Stop(Program.Nodes.Num() + Slot);
    Tell(How, State.Overs[Slot].Sequence);
    LAnimationGraphStatesLibrary::Clear(State.Overs[Slot]);
}

void MAnimationRun::Hold(int32 Index)
{
    FAnimationMemory& Memory = State.Memories[Index];
    if (Memory.LastRun == 0 || Memory.LastRun == State.Step)
    {
        return;
    }
    Memory.LastRun = State.Step;
    Memory.bUnseen = true;
    Memory.Output.Pose = IndexNone;
    if (Memory.bPlays)
    {
        // A range that lasts ends here, and begins again when the sequence goes on
        Where.Sequence = Memory.Play.Sequence;
        LSequencePlaysLibrary::Close(Memory.Play, LAnimationSetsLibrary::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
    }
    if (Index >= Program.Nodes.Num())
    {
        return;
    }
    const FAnimationProgramNode& Info = Program.Nodes[Index];
    for (const FAnimationProgramInput& Input : Info.Inputs)
    {
        // What it uses from a level above belongs to that level
        if (Program.Nodes[Input.Node].Holder == Info.Holder)
        {
            Hold(Input.Node);
        }
    }
    for (int32 Inside = Index + 1; Inside < Info.End; ++Inside)
    {
        Hold(Inside);
    }
    if (Info.Slot != IndexNone)
    {
        Hold(Program.Nodes.Num() + Info.Slot);
    }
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
    Memory.OldPose = Memory.Output.Pose;
    Memory.OldShare = Memory.Output.Share;
    Memory.LastRun = State.Step;
    Memory.Seconds = Time;
    Memory.bUnseen = bUnseen;
    Memory.Output = FAnimationOutput();
    FAnimationOutput Out;
    Program.Nodes[Index].Value->Run(*this, Out);
    MixFade(Index, Time, Out);
    Memory.Output = Out;
    Node = OldNode;
    Seconds = OldSeconds;
    bNew = bOldNew;
    return Out;
}

void MAnimationRun::Play(FStringView Sequence, float Speed, EAnimationLoop Loop, float Start, FAnimationOutput& Out)
{
    MovePlay(Node, Sequence, Speed, Loop, Start, Seconds);
    Show(Node, Out);
}

void MAnimationRun::MovePlay(int32 Index, FStringView Name, float Speed, EAnimationLoop Loop, float Start, float Time)
{
    FAnimationMemory& Memory = State.Memories[Index];
    const FAnimationSequence* const Sequence = LAnimationSetsLibrary::FindSequence(Set, Name);
    if (Sequence == nullptr)
    {
        return;
    }
    Memory.Length = Sets.GetLength(Set, *Sequence);
    Memory.Speed = Speed;
    if (Memory.bPlays && Memory.Play.Sequence != Sequence->Name)
    {
        // Another sequence takes the place of the one that plays
        Where.Sequence = Memory.Play.Sequence;
        LSequencePlaysLibrary::Close(Memory.Play, LAnimationSetsLibrary::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
        Memory.bPlays = false;
    }
    if (!Memory.bPlays)
    {
        Memory.bPlays = true;
        Memory.Play = LSequencePlaysLibrary::Start(*Sequence, Memory.Length, Speed < 0.0f);
        if (Start > 0.0f)
        {
            Memory.Play.Time = LMathLibrary::Min(Start, Memory.Length);
        }
        if (!bUnseen)
        {
            Tell(EAnimatorTold::Started, Sequence->Name);
        }
    }

    // A state that is left at the end does not begin another round, and its time to the end is exact
    const bool bLoops = Loop == EAnimationLoop::AsTheSequence ? Sequence->bLoop : Loop == EAnimationLoop::Loop;
    const bool bLeaves = Leaving == Index;
    const float Way = !bLeaves ? Time * Speed : Speed < 0.0f ? -Memory.Play.Time : Memory.Length - Memory.Play.Time;
    Memory.Play.bLoop = bLoops && !bLeaves;
    const int32 Rounds = Memory.Play.Rounds;
    const bool bWasDone = Memory.Play.bDone;
    const FSequencePicture* const Main = LAnimationSetsLibrary::FindPicture(*Sequence, {}, Direction);
    Where.Sequence = Sequence->Name;
    if (bUnseen)
    {
        // Nobody sees it, so what lasted ends and nothing new happens
        LSequencePlaysLibrary::Close(Memory.Play, Sequence, Where, Calls);
        TArray<FNotifyCall> Unheard;
        LSequencePlaysLibrary::Advance(Memory.Play, *Sequence, Memory.Length, Way, Where, nullptr, Unheard);
        Memory.Play.Open.Clear();
        return;
    }
    LSequencePlaysLibrary::Advance(Memory.Play, *Sequence, Memory.Length, Way, Where, Main != nullptr ? Sets.FindFlipbook(Main->Flipbook) : nullptr, Calls);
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
        LSequencePlaysLibrary::Close(Memory.Play, LAnimationSetsLibrary::FindSequence(Set, Memory.Play.Sequence), Where, Calls);
    }
    if (Index < Program.Nodes.Num() && Program.Nodes[Index].bMachine && Memory.Choice != IndexNone)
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

void MAnimationRun::StopAll(int32 Index)
{
    if (State.Memories[Index].LastRun == 0)
    {
        return;
    }
    Stop(Index);
    StopInside(Index);
    for (const FAnimationProgramInput& Input : Program.Nodes[Index].Inputs)
    {
        // What it uses from a level above belongs to that level
        if (Program.Nodes[Input.Node].Holder == Program.Nodes[Index].Holder)
        {
            StopAll(Input.Node);
        }
    }
}

TOptional<float> MAnimationRun::GetLeft(int32 Index) const
{
    // A sequence that the set does not have is over at once
    const FAnimationMemory& Memory = State.Memories[Index];
    if (const int32 Slot = Index - Program.Nodes.Num(); Slot >= 0 && State.Overs[Slot].bStarts)
    {
        // What was just asked for has not begun
        return {};
    }
    if (!Memory.bPlays || Memory.Play.bDone || Memory.Length <= 0.0f)
    {
        return 0.0f;
    }
    if (Memory.Speed == 0.0f)
    {
        return {};
    }
    return (Memory.Speed > 0.0f ? Memory.Length - Memory.Play.Time : Memory.Play.Time) / LMathLibrary::Abs(Memory.Speed);
}

void MAnimationRun::Tell(EAnimatorTold What, const FString& Name)
{
    FAnimatorTold& Added = Told.Emplace();
    Added.Entity = Where.Entity;
    Added.Name = Name;
    Added.What = What;
}
