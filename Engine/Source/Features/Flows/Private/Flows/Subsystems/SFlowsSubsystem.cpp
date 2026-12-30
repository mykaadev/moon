#include "Flows/Subsystems/SFlowsSubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Flows/Libraries/LFlowRunsLibrary.h"
#include "Flows/Libraries/LFlowTextLibrary.h"
#include "Flows/Libraries/LFlowsLibrary.h"
#include "Flows/Subsystems/SFlowsToolSubsystem.h"
#include "Flows/Types/FFlowSettings.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

static constexpr FLogCategory LogFlows = FLogCategory("Flows");

void SFlowsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PrePhysics;
    Types.RegisterSubsystem<SFlowsSubsystem>(MoveTemp(Type));
}

void SFlowsSubsystem::Initialize(MSession& Session)
{
    Files = Session.FindSubsystem<SDataLibrarySubsystem>();
    Assets = Session.FindSubsystem<MAssetRegistry>();
    Tool = Session.FindSubsystem<SFlowsToolSubsystem>();
}

void SFlowsSubsystem::Deinitialize()
{
    if (Tool != nullptr)
    {
        Tool->Leave(*this);
    }
}

void SFlowsSubsystem::OnStart(MWorld& InWorld)
{
    World = &InWorld;
    if (Tool != nullptr)
    {
        Tool->Watch(*this);
    }
}

void SFlowsSubsystem::StartScene()
{
    bStarted = true;
    for (const FSceneFlow& Each : LSceneLibrary::GetSettings<FFlowSettings>(*World).Flows)
    {
        FFlowPlay Settings;
        Settings.Flow = Each.Flow;
        Settings.Entity = Each.Entity.Resolve(*World);
        Settings.Name = Each.SaveName;
        if (const TResult<int32> Started = Play(MoveTemp(Settings)); Started.IsError())
        {
            LLogLibrary::Warning(LogFlows, "A flow of the scene cannot start: {}", Started.GetError().Message);
        }
    }
}

void SFlowsSubsystem::OnFixedUpdate(MWorld& InWorld, float FixedDeltaTime)
{
    World = &InWorld;
    ENGINE_TRACE_SCOPE("Flows.Run");
    if (!bStarted)
    {
        StartScene();
    }

    // A step can start other flows, which begin in the next step of time
    for (MFlowRun* const Run : GetRuns())
    {
        if (Run->bAbout && !Run->Play.Entity.IsValid())
        {
            Stop(Run->GetId());
        }
        if (Run->bOver)
        {
            continue;
        }
        if (Run->bWaits)
        {
            Begin(*Run);
        }
        else
        {
            LFlowRunsLibrary::Advance(*Run, FixedDeltaTime, [this](const FFlowEvent& Event, bool bLeft) { Tell(Event, bLeft); });
        }
    }
    LetGo();
}

TResult<int32> SFlowsSubsystem::Play(const FAssetId& Flow, FEntity About)
{
    FFlowPlay Settings;
    Settings.Flow = Flow;
    Settings.Entity = About;
    return Play(MoveTemp(Settings));
}

TResult<int32> SFlowsSubsystem::Play(FFlowPlay Settings)
{
    MWorld* const In = World != nullptr ? World : Settings.Entity.IsValid() ? Settings.Entity.GetWorld() : nullptr;
    if (In == nullptr || Files == nullptr || Assets == nullptr)
    {
        return MakeError("Flows run in a game that has started.");
    }
    World = In;
    const FFlow* const Flow = LFlowsLibrary::Find(*Files, *Assets, Settings.Flow);
    if (Flow == nullptr)
    {
        return MakeError("The flow {} cannot be read.", Settings.Flow.ToString());
    }
    if (const MFlowRun* const Parent = Find(Settings.Parent); Parent != nullptr && GetDepth(*Parent) + 1 >= MostDepth)
    {
        return MakeError("More than {} flows run each other. A flow that runs itself needs a way to end.", MostDepth);
    }
    const FString Name = Settings.Name;
    Over.RemoveAll([&Name](const FFlowState& Each) { return !Name.IsEmpty() && Each.Name == Name; });
    TUniquePtr<MFlowRun>& Run = Runs.Emplace(TUniquePtr<MFlowRun>(new MFlowRun(*In, *Flow, MoveTemp(Settings), ++LastId)));
    const int32 Restored = Waiting.IndexOfByPredicate([&Name](const FFlowState& Each) { return !Name.IsEmpty() && Each.Name == Name; });
    if (Restored != IndexNone)
    {
        LFlowRunsLibrary::Restore(*Run, Waiting[Restored]);
        Run->bWaits = Waiting[Restored].Nodes.IsEmpty();
        Run->bOver = Run->bOver && !Run->bWaits;
        Waiting.RemoveAt(Restored);
    }
    return LastId;
}

void SFlowsSubsystem::Begin(MFlowRun& Run)
{
    const FString& Channel = Run.Flow.Channel;
    // The next one waits until everybody heard that the one before is over
    const bool bBusy = !Channel.IsEmpty() && Runs.ContainsByPredicate([&Run, &Channel](const TUniquePtr<MFlowRun>& Each)
    {
        return Each.Get() != &Run && !Each->bWaits && !Each->bTold && Each->Flow.Channel == Channel;
    });
    if (!bBusy)
    {
        Run.bWaits = false;
        LFlowRunsLibrary::Begin(Run, [this](const FFlowEvent& Event, bool bLeft) { Tell(Event, bLeft); });
    }
}

void SFlowsSubsystem::Stop(int32 Id)
{
    if (MFlowRun* const Run = Find(Id); Run != nullptr && !Run->bOver)
    {
        Run->bOver = true;
        Run->bStopped = true;
    }
}

bool SFlowsSubsystem::Skip(int32 Id)
{
    MFlowRun* const Run = Find(Id);
    if (Run == nullptr || !Run->Flow.bCanSkip || Run->bWaits || Run->bOver)
    {
        return false;
    }
    LFlowRunsLibrary::Skip(*Run, [this](const FFlowEvent& Event, bool bLeft) { Tell(Event, bLeft); });
    return true;
}

bool SFlowsSubsystem::Jump(int32 Id, FStringView Node)
{
    MFlowRun* const Run = Find(Id);
    if (Run == nullptr || Run->bOver || !LFlowRunsLibrary::Jump(*Run, Node, [this](const FFlowEvent& Event, bool bLeft) { Tell(Event, bLeft); }))
    {
        return false;
    }
    Run->bWaits = false;
    return true;
}

void SFlowsSubsystem::Answer(int32 Id, FStringView Node, FStringView Exit)
{
    if (MFlowRun* const Run = Find(Id))
    {
        FFlowOutput& Answer = Run->Answers.Emplace();
        Answer.Name = FString(Node);
        Answer.Text = FString(Exit);
    }
}

void SFlowsSubsystem::Send(FStringView Signal)
{
    for (const TUniquePtr<MFlowRun>& Run : Runs)
    {
        FFlowOutput* Sent = Run->Signals.FindByPredicate([Signal](const FFlowOutput& Each) { return Each.Name == Signal; });
        if (Sent == nullptr)
        {
            Sent = &Run->Signals.Emplace();
            Sent->Name = FString(Signal);
        }
        Sent->Text = LFlowTextLibrary::Write(LFlowTextLibrary::Read<int32>(Sent->Text).Get(0) + 1);
    }
    if (World != nullptr)
    {
        OnSignal.Broadcast(*World, FString(Signal));
    }
}

MFlowRun* SFlowsSubsystem::Find(int32 Id) const
{
    const TUniquePtr<MFlowRun>* const Found = Runs.FindByPredicate([Id](const TUniquePtr<MFlowRun>& Each) { return Each->GetId() == Id; });
    return Found != nullptr ? Found->Get() : nullptr;
}

MFlowRun* SFlowsSubsystem::FindByName(FStringView Name) const
{
    for (int32 Index = Runs.Num() - 1; Index >= 0; --Index)
    {
        if (Runs[Index]->GetPlay().Name == Name)
        {
            return Runs[Index].Get();
        }
    }
    return nullptr;
}

TArray<MFlowRun*> SFlowsSubsystem::GetRuns() const
{
    TArray<MFlowRun*> All;
    for (const TUniquePtr<MFlowRun>& Run : Runs)
    {
        All.Add(Run.Get());
    }
    return All;
}

TArray<FFlowState> SFlowsSubsystem::Save() const
{
    // Also what was loaded and did not start yet, such as in a part of the world that the player did not go to
    TArray<FFlowState> States = Over;
    States.Append(Waiting);
    for (const TUniquePtr<MFlowRun>& Run : Runs)
    {
        if (IsSaved(*Run))
        {
            States.Add(LFlowRunsLibrary::Save(*Run));
        }
    }
    return States;
}

void SFlowsSubsystem::Restore(TArray<FFlowState> States)
{
    Waiting = MoveTemp(States);
}

TArray<FFlowAnswer> SFlowsSubsystem::GetAnswers(int32 Id, FStringView Node) const
{
    TArray<FFlowAnswer> Answers;
    if (MFlowRun* const Run = Find(Id))
    {
        LFlowRunsLibrary::With(*Run, Node, [Run, &Answers](const FFlowStep& Step) { Step.AddAnswers(*Run, Answers); });
    }
    return Answers;
}

FString SFlowsSubsystem::Explain(int32 Id, FStringView Node) const
{
    FString Text;
    if (MFlowRun* const Run = Find(Id))
    {
        LFlowRunsLibrary::With(*Run, Node, [Run, &Text](const FFlowStep& Step) { Text = Step.Explain(*Run); });
    }
    return Text;
}

TOptional<float> SFlowsSubsystem::GetProgress(int32 Id, FStringView Node) const
{
    TOptional<float> Progress;
    if (MFlowRun* const Run = Find(Id))
    {
        LFlowRunsLibrary::With(*Run, Node, [Run, &Progress](const FFlowStep& Step) { Progress = Step.GetProgress(*Run); });
    }
    return Progress;
}

FString SFlowsSubsystem::GetName(const MFlowRun& Run) const
{
    const FAssetEntry* const Entry = Assets != nullptr ? Assets->FindAsset(Run.GetPlay().Flow) : nullptr;
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString("Flow");
}

int32 SFlowsSubsystem::GetDepth(const MFlowRun& Run) const
{
    int32 Depth = 0;
    for (const MFlowRun* Each = Find(Run.GetPlay().Parent); Each != nullptr && Depth < MostDepth; Each = Find(Each->GetPlay().Parent))
    {
        ++Depth;
    }
    return Depth;
}

void SFlowsSubsystem::Tell(const FFlowEvent& Event, bool bLeft) const
{
    (bLeft ? OnLeft : OnStep).Broadcast(*World, Event);
}

bool SFlowsSubsystem::IsSaved(const MFlowRun& Run) const
{
    return !Run.bStopped && !Run.Play.Name.IsEmpty() && FindByName(Run.Play.Name) == &Run;
}

void SFlowsSubsystem::LetGo()
{
    for (MFlowRun* const Run : GetRuns())
    {
        if (!Run->bOver)
        {
            continue;
        }
        if (Run->bTold)
        {
            if (IsSaved(*Run))
            {
                Over.Add(LFlowRunsLibrary::Save(*Run));
            }
            Runs.RemoveAll([Run](const TUniquePtr<MFlowRun>& Each) { return Each.Get() == Run; });
            continue;
        }
        Run->bTold = true;
        LFlowRunsLibrary::EndSteps(*Run);
        FFlowEvent Event;
        Event.Run = Run;
        Event.Exit = Run->GetEnding();
        OnEnded.Broadcast(*World, Event);
    }
}
