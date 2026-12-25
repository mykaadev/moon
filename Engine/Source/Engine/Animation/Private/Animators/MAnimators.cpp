#include "Animators/MAnimators.h"

#include "AnimationGraphs/Library/FAnimationGraphStates.h"
#include "AnimationGraphs/MAnimationRun.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Components/FAnimatorPoseComponent.h"
#include "Animators/Library/FAnimatorPlays.h"
#include "Animators/Library/FAnimators.h"
#include "Animators/Library/FSequencePlays.h"
#include "Clips/Components/ClipComponents.h"
#include "Clips/Library/FBoneAttachments.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Poses/Data/FSequenceClip.h"
#include "Poses/Library/FPoseSteps.h"
#include "World/MSession.h"
#include "World/MWorld.h"

// How many poses a worker takes at once
static constexpr int32 PosesPerJob = 8;

void MAnimators::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&FReflection::GetStruct<FAnimatorComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MAnimators>(MoveTemp(Type));
}

void MAnimators::Initialize(MSession& InSession)
{
    Session = &InSession;
    Sets = InSession.FindSubsystem<MAnimationSets>();
    Jobs = InSession.FindSubsystem<MJobSystem>();
}

void MAnimators::OnStart(MWorld& World)
{
    Move(World, EWhich::All, 0.0f);
}

void MAnimators::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    Move(World, EWhich::InGameTime, FixedDeltaTime);
}

void MAnimators::OnUpdate(MWorld& World, float)
{
    Move(World, EWhich::InRealTime, Session != nullptr ? Session->GetFrameSeconds() : 0.0f);
    ShowPoses(World);
}

void MAnimators::OnEditUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    if (Sets == nullptr)
    {
        return;
    }
    TArray<MEntity> All;
    World.Each<FAnimatorComponent, FStaticMeshComponent>([&All](MEntity Entity, const FAnimatorComponent&, const FStaticMeshComponent&) { All.Add(Entity); });
    for (const MEntity Entity : All)
    {
        // Only what changed is worked out again
        const FAnimatorComponent& Animator = Entity.GetComponent<FAnimatorComponent>();
        const TSharedPtr<const FMeshData> Mesh = Sets->FindModel(Entity.GetComponent<FStaticMeshComponent>().Mesh);
        FAnimatorPoseComponent& Pose = Entity.FindOrAddComponent<FAnimatorPoseComponent>();
        FString Key = FString::Format("{} {} {} {}", Animator.Set, Animator.Graph, Animator.Sequence, Sets->GetForgetCount());
        if (Pose.Key == Key && Pose.Mesh == Mesh)
        {
            continue;
        }
        const TSharedPtr<const FMeshPose> Shown = Mesh.IsValid() ? FAnimators::PoseAt(Entity, 0.0f, *Session) : nullptr;
        if (Shown.IsValid())
        {
            Pose.Key = MoveTemp(Key);
            Pose.Mesh = Mesh;
            FPoseComponent& Drawn = Entity.FindOrAddComponent<FPoseComponent>();
            Drawn.Pose = Shown;
            Drawn.Nodes = Shown->Nodes;
        }
        else if (Entity.HasComponent<FPoseComponent>() && !Entity.HasComponent<FClipComponent>())
        {
            Pose.Key = FString();
            Entity.RemoveComponent<FPoseComponent>();
        }
    }
}

void MAnimators::Move(MWorld& World, EWhich Which, float DeltaTime)
{
    if (Sets == nullptr)
    {
        return;
    }
    const auto MoveOne = [this, Which, DeltaTime](MEntity Entity, const FAnimatorComponent& Animator)
    {
        const bool bMoves = Which == EWhich::All || Animator.bIgnoreTimeScale == (Which == EWhich::InRealTime);
        if (bMoves && Entity.IsActive())
        {
            Step(Entity, Animator, DeltaTime);
        }
    };
    World.Each<FAnimatorComponent>(MoveOne);
    WorkPoses(World);
    Tell(World, DeltaTime);
}

void MAnimators::Step(MEntity Entity, const FAnimatorComponent& Animator, float DeltaTime)
{
    FAnimatorStateComponent& State = Entity.FindOrAddComponent<FAnimatorStateComponent>();
    const FAnimationSet* const Set = Animator.Graph.IsValid() ? StepGraph(Entity, Animator, State, DeltaTime) : StepSequence(Entity, Animator, State, DeltaTime);
    if (Set == nullptr || Set->Model.IsValid())
    {
        return;
    }
    const auto ShowOne = [this, &Animator, &State, Set](MEntity Shown, FStringView Layer, bool bPart)
    {
        const FAnimatorPlay& Play = FAnimatorPlays::Find(State, *Set, Layer);
        if (const FAnimationSequence* const Sequence = FAnimatorPlays::FindSequence(*Set, Play))
        {
            Show(Shown, Animator, *Set, *Sequence, Layer, Play.Direction, FAnimatorPlays::GetShare(Play), bPart);
        }
    };

    // Its own sprite is the first layer, unless it says which one it is
    const FAnimationLayerComponent* const Own = Entity.FindComponent<FAnimationLayerComponent>();
    ShowOne(Entity, Own != nullptr ? FStringView(Own->Layer) : FStringView(), false);
    if (Set->Layers.Num() > 1)
    {
        for (const MEntity Child : Entity.GetChildren())
        {
            if (const FAnimationLayerComponent* const Layer = Child.FindComponent<FAnimationLayerComponent>(); Layer != nullptr && !Child.HasComponent<FAnimatorComponent>())
            {
                ShowOne(Child, Layer->Layer, true);
            }
        }
    }
}

const FAnimationSet* MAnimators::StepSequence(MEntity Entity, const FAnimatorComponent& Animator, FAnimatorStateComponent& State, float DeltaTime)
{
    const FAnimationSet* const Set = Sets->FindSet(Animator.Set);
    const TSharedPtr<const FMeshData> Mesh = Set != nullptr ? FindMesh(Entity, *Set) : nullptr;
    if (Set != nullptr && Set->Model.IsValid() && !Mesh.IsValid())
    {
        return nullptr;
    }
    const FAnimationSequence* const Wanted = Set == nullptr || Set->Sequences.IsEmpty() ? nullptr
        : Animator.Sequence.IsEmpty()                                                   ? &Set->Sequences[0]
                                                                                        : FAnimationSets::FindSequence(*Set, Animator.Sequence);
    FAnimationNotifyRun Run;
    Run.Entity = Entity;
    Run.Sequence = State.Main.Play.Sequence;
    Run.bMirror = State.Main.bMirror;
    const auto TellOf = [this, Entity](const FAnimationSequence& Sequence, EAnimatorTold What)
    {
        FAnimatorTold& Added = Told.Emplace();
        Added.Entity = Entity;
        Added.Name = Sequence.Name;
        Added.What = What;
    };

    // Another sequence takes the place of the one that plays. One that the set does not have changes nothing
    const bool bStarts = Wanted != nullptr && (State.bRestart || State.Set != Animator.Set || State.Main.Play.Sequence != Wanted->Name);
    if (bStarts)
    {
        const FAnimationSet* const Old = Sets->FindSet(State.Set);
        FSequencePlays::Close(State.Main.Play, Old != nullptr ? FAnimationSets::FindSequence(*Old, State.Main.Play.Sequence) : nullptr, Run, Calls);
        State.Set = Animator.Set;
        State.bRestart = false;
        State.Main.From = IndexNone;
        State.Layers.Clear();
        State.Main.Play = FSequencePlays::Start(*Wanted, Sets->GetLength(*Set, *Wanted), Animator.Speed < 0.0f);
        Run.Sequence = Wanted->Name;
        TellOf(*Wanted, EAnimatorTold::Started);
    }
    const FAnimationSequence* const Sequence = Wanted != nullptr || Set == nullptr ? Wanted : FAnimationSets::FindSequence(*Set, State.Main.Play.Sequence);
    if (Sequence == nullptr)
    {
        return nullptr;
    }
    State.Main.Length = Sets->GetLength(*Set, *Sequence);
    State.Main.Play.bLoop = Sequence->bLoop;
    State.Main.Speed = Animator.Speed;
    FAnimatorPlays::Turn(State.Main, *Sequence, Animator.Facing);
    Run.bMirror = State.Main.bMirror;
    if (Animator.bPlaying)
    {
        const int32 Rounds = State.Main.Play.Rounds;
        const bool bWasDone = State.Main.Play.bDone;
        const FSequencePicture* const Main = FAnimationSets::FindPicture(*Sequence, {}, State.Main.Direction);
        FSequencePlays::Advance(State.Main.Play, *Sequence, State.Main.Length, DeltaTime * Animator.Speed, Run, Main != nullptr ? Sets->FindFlipbook(Main->Flipbook) : nullptr, Calls);
        if (State.Main.Play.Rounds != Rounds || State.Main.Play.bDone != bWasDone)
        {
            TellOf(*Sequence, State.Main.Play.bDone ? EAnimatorTold::Completed : EAnimatorTold::Looped);
        }
    }
    if (const TSharedPtr<const FSequenceClip> Clip = Mesh.IsValid() ? Sets->FindClip(*Set, *Sequence, Mesh) : nullptr; Clip.IsValid())
    {
        TArray<FPoseStep> Steps;
        FPoseStep& Pose = Steps.Emplace();
        Pose.Clip = Clip;
        Pose.Time = State.Main.Play.Time;
        TakePose(Entity, Mesh, Steps, 0);
    }
    return Set;
}

const FAnimationSet* MAnimators::StepGraph(MEntity Entity, const FAnimatorComponent& Animator, FAnimatorStateComponent& State, float DeltaTime)
{
    FAnimationGraphStateComponent* const Graph = FAnimationGraphStates::FindOrMake(Entity);
    const FAssetId SetId = Graph == nullptr || Animator.Set.IsValid() ? Animator.Set : Graph->Program->Source.Set;
    const FAnimationSet* const Set = Graph != nullptr ? Sets->FindSet(SetId) : nullptr;
    const TSharedPtr<const FMeshData> Mesh = Set != nullptr ? FindMesh(Entity, *Set) : nullptr;
    if (Set == nullptr || (Set->Model.IsValid() && !Mesh.IsValid()))
    {
        return nullptr;
    }
    if (Graph->Mesh != Mesh)
    {
        // The recipes of another mesh do not fit this one
        FAnimationGraphStates::ForgetPoses(*Graph);
        Graph->Mesh = Mesh;
    }
    FAnimationNotifyRun Where;
    Where.Entity = Entity;
    Where.bMirror = State.Main.bMirror;
    if (State.Set != SetId)
    {
        // The same sequences go on with the pictures of the new set
        if (const FAnimationSet* const Old = Sets->FindSet(State.Set))
        {
            MAnimationRun(*Graph, *Old, *Sets, Where, State.Main.Direction, Calls, Told).CloseNotifies();
        }
        State.Set = SetId;
    }
    if (Animator.bPlaying || Graph->Step == 0)
    {
        const int32 FirstCall = Calls.Num();
        FAnimationGraphStates::BeginStep(*Graph, Entity);
        MAnimationRun(*Graph, *Set, *Sets, Where, State.Main.Direction, Calls, Told).Step(DeltaTime * FMath::Max(Animator.Speed, 0.0f));
        FAnimationGraphStates::EndStep(*Graph, DeltaTime, Calls, FirstCall);
    }

    FAnimatorPlays::Take(State, *Graph, *Set, Animator.Facing);
    if (Mesh.IsValid())
    {
        TakePose(Entity, Mesh, Graph->Steps, Graph->Shown.Pose);
    }
    return Set;
}

const FSequencePicture* MAnimators::Show(MEntity Entity, const FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence, FStringView Layer,
    int32 Direction, float Share, bool bPart) const
{
    const FSpriteComponent* const Sprite = Entity.FindComponent<FSpriteComponent>();
    if (Sprite == nullptr)
    {
        return nullptr;
    }
    FSpriteComponent Shown = *Sprite;
    const FSequencePicture* const Picture = ShowLayer(Animator, Set, Sequence, Layer, Direction, Share, *Sets, Shown);
    if (bPart)
    {
        Shown.bWithParent = true;
        Shown.DrawOrder = FAnimationSets::GetPart(Set, Layer, Picture);
    }

    // Only a new picture changes the sprite
    if (Shown.Texture != Sprite->Texture || Shown.Piece != Sprite->Piece || Shown.bMirror != Sprite->bMirror || Shown.Offset != Sprite->Offset || Shown.DrawOrder != Sprite->DrawOrder
        || Shown.bSizeFromPiece != Sprite->bSizeFromPiece || Shown.bWithParent != Sprite->bWithParent)
    {
        Entity.EditComponent<FSpriteComponent>() = Shown;
    }
    return Picture;
}

const FSequencePicture* MAnimators::ShowLayer(const FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence, FStringView Layer, int32 Direction, float Share,
    MAnimationSets& Sets, FSpriteComponent& Sprite)
{
    // The skin on top that has a picture for the layer, or else the set itself
    const FStringView Key = FAnimationSets::GetLayerKey(Set, Layer);
    const FSequencePicture* Picture = nullptr;
    for (int32 Index = Animator.Skins.Num() - 1; Index >= 0 && Picture == nullptr; --Index)
    {
        const FAnimatorSkin& Skin = Animator.Skins[Index];
        const FAnimationSet* const Dress = Skin.Layer.IsEmpty() || FAnimationSets::GetLayerKey(Set, Skin.Layer) == Key ? Sets.FindSet(Skin.Set) : nullptr;
        const FAnimationSequence* const Same = Dress != nullptr ? FAnimationSets::FindSequence(*Dress, Sequence.Name) : nullptr;
        Picture = Same != nullptr ? FAnimationSets::FindPicture(*Same, Key, Direction) : nullptr;
    }
    if (Picture == nullptr)
    {
        Picture = FAnimationSets::FindPicture(Sequence, Key, Direction);
    }
    const FFlipbook* const Flipbook = Picture != nullptr ? Sets.FindFlipbook(Picture->Flipbook) : nullptr;
    const int32 Frame = Flipbook != nullptr ? FAnimationSets::GetFrameAt(*Flipbook, Share) : IndexNone;
    if (Frame == IndexNone)
    {
        // A layer without a picture shows nothing for as long as the sequence plays
        Sprite.Texture = FAssetId();
        Sprite.Piece = FString();
        return nullptr;
    }
    Sprite.Texture = Flipbook->Texture;
    Sprite.Piece = Flipbook->Frames[Frame].Piece;
    Sprite.bMirror = Picture->bMirror;
    Sprite.Offset = Picture->Offset;
    Sprite.bSizeFromPiece = true;
    return Picture;
}

TSharedPtr<const FMeshData> MAnimators::FindMesh(MEntity Entity, const FAnimationSet& Set) const
{
    const FStaticMeshComponent* const Shown = Set.Model.IsValid() ? Entity.FindComponent<FStaticMeshComponent>() : nullptr;
    return Shown != nullptr && Sets->IsReady(Set) ? Sets->FindModel(Shown->Mesh) : nullptr;
}

void MAnimators::TakePose(MEntity Entity, const TSharedPtr<const FMeshData>& Mesh, const TArray<FPoseStep>& Steps, int32 Place)
{
    FAnimatorPoseComponent& Pose = Entity.FindOrAddComponent<FAnimatorPoseComponent>();
    if (Pose.Mesh != Mesh)
    {
        Pose = FAnimatorPoseComponent();
        Pose.Mesh = Mesh;
    }

    // A graph that shows nothing now keeps the pose that it is in
    if (Steps.IsValidIndex(Place))
    {
        Pose.Steps.SetNum(0);
        (void)FPoseSteps::Copy(Steps, Place, Pose.Steps);
        Pose.bDue = true;
    }
}

void MAnimators::WorkPoses(MWorld& World)
{
    ENGINE_TRACE_SCOPE("Animators.Work");
    TArray<FAnimatorPoseComponent*> Due;
    TArray<MEntity> Held;
    World.Each<FAnimatorPoseComponent>([&Due, &Held](MEntity Entity, const FAnimatorPoseComponent& Pose)
    {
        if (Pose.bDue)
        {
            Due.Add(&Entity.EditComponent<FAnimatorPoseComponent>());
            if (FBoneAttachments::HasAny(Entity))
            {
                Held.Add(Entity);
            }
        }
    });
    const auto Work = [&Due](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            FAnimatorPoseComponent& Pose = *Due[Index];
            Swap(Pose.Last, Pose.Now);
            FPoseSteps::Work(Pose.Steps, Pose.Steps.Num() - 1, *Pose.Mesh, Pose.Now);
            if (Pose.Last.Num() != Pose.Now.Num())
            {
                Pose.Last = Pose.Now;
            }
            Pose.bShown = Pose.bShown && Pose.Last == Pose.Now;
            Pose.bDue = false;
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Due.Num(), PosesPerJob, Work);
    }
    else
    {
        Work(0, Due.Num(), 0);
    }
    for (const MEntity Entity : Held)
    {
        Entity.FindOrAddComponent<FPoseComponent>().Nodes = Entity.GetComponent<FAnimatorPoseComponent>().Now;
    }
}

void MAnimators::ShowPoses(MWorld& World)
{
    ENGINE_TRACE_SCOPE("Animators.Show");
    TArray<MEntity> Shown;
    TArray<MEntity> Left;
    World.Each<FAnimatorPoseComponent>([&Shown, &Left](MEntity Entity, const FAnimatorPoseComponent& Pose)
    {
        if (!Entity.HasComponent<FAnimatorComponent>() || !Entity.HasComponent<FStaticMeshComponent>())
        {
            Left.Add(Entity);
        }
        else if (!Pose.bShown && !Pose.Now.IsEmpty())
        {
            Shown.Add(Entity);
        }
    });
    TArray<TSharedPtr<const FMeshPose>> Poses;
    Poses.SetNum(Shown.Num());
    const float Blend = World.GetDrawnBlend();
    const auto Make = [&Shown, &Poses, Blend](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            // An Animator in real time moves with the frames, not between steps
            const FAnimatorPoseComponent& Pose = Shown[Index].GetComponent<FAnimatorPoseComponent>();
            const float Share = Shown[Index].GetComponent<FAnimatorComponent>().bIgnoreTimeScale ? 1.0f : Blend;
            TArray<FTransform> Nodes = Pose.Now;
            if (Share < 1.0f)
            {
                FPoseSteps::Blend(Pose.Last, Pose.Now, Share, Nodes);
            }
            Poses[Index] = FMeshPoses::MakePose(Pose.Mesh, MoveTemp(Nodes));
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Shown.Num(), PosesPerJob, Make);
    }
    else
    {
        Make(0, Shown.Num(), 0);
    }
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        FAnimatorPoseComponent& Pose = Shown[Index].EditComponent<FAnimatorPoseComponent>();
        Pose.bShown = Pose.Last == Pose.Now;
        Shown[Index].FindOrAddComponent<FPoseComponent>().Pose = Poses[Index];
    }
    for (const MEntity Entity : Left)
    {
        Entity.RemoveComponent<FAnimatorPoseComponent>();
        if (Entity.HasComponent<FPoseComponent>())
        {
            Entity.RemoveComponent<FPoseComponent>();
        }
    }
}

void MAnimators::Tell(MWorld& World, float DeltaTime)
{
    const auto Fire = [&World](MEntity Entity, const FString& Name, TBehaviorEvent<const FString&> FAnimatorEvents::* Event)
    {
        if (const FAnimatorEvents* const Events = Entity.IsValid() ? Entity.FindComponent<FAnimatorEvents>() : nullptr)
        {
            (Events->*Event).Broadcast(World, Name);
        }
    };
    for (const FAnimatorTold& Each : Told)
    {
        if (Each.What == EAnimatorTold::Started)
        {
            Fire(Each.Entity, Each.Name, &FAnimatorEvents::OnStarted);
        }
        else if (Each.What == EAnimatorTold::StateEntered || Each.What == EAnimatorTold::StateLeft)
        {
            Fire(Each.Entity, Each.Name, Each.What == EAnimatorTold::StateEntered ? &FAnimatorEvents::OnStateEntered : &FAnimatorEvents::OnStateLeft);
        }
    }
    for (const FNotifyCall& Call : Calls)
    {
        if (!Call.Run.Entity.IsValid())
        {
            continue;
        }
        if (Call.Notify == nullptr)
        {
            Fire(Call.Run.Entity, Call.Event, &FAnimatorEvents::OnNotify);
        }
        else if (Call.Moment == ENotifyMoment::Begin)
        {
            Call.Notify->OnBegin(Call.Run);
        }
        else if (Call.Moment == ENotifyMoment::Tick)
        {
            Call.Notify->OnTick(Call.Run, DeltaTime);
        }
        else
        {
            Call.Notify->OnEnd(Call.Run);
        }
    }
    for (const FAnimatorTold& Each : Told)
    {
        if (Each.What == EAnimatorTold::Looped || Each.What == EAnimatorTold::Completed)
        {
            Fire(Each.Entity, Each.Name, Each.What == EAnimatorTold::Looped ? &FAnimatorEvents::OnLooped : &FAnimatorEvents::OnCompleted);
        }
        else if (Each.What == EAnimatorTold::OverCompleted || Each.What == EAnimatorTold::OverCancelled)
        {
            if (const FAnimatorEvents* const Events = Each.Entity.IsValid() ? Each.Entity.FindComponent<FAnimatorEvents>() : nullptr)
            {
                Events->OnOverEnded.Broadcast(World, Each.Name, Each.What == EAnimatorTold::OverCompleted);
            }
        }
    }
    Calls.SetNum(0);
    Told.SetNum(0);
}
