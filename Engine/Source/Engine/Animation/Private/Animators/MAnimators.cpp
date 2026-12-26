#include "Animators/MAnimators.h"

#include "AnimationGraphs/Library/FAnimationGraphStates.h"
#include "AnimationGraphs/MAnimationRun.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Components/FAnimatorPoseComponent.h"
#include "Animators/Data/FAnimatorMove.h"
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
#include "Poses/Library/FPoseRates.h"
#include "Poses/Library/FPoseSteps.h"
#include "Rendering/RenderingTypes.h"
#include "World/MSession.h"
#include "World/MWorld.h"

// How many Animators a worker takes at once
static constexpr int32 AnimatorsPerJob = 8;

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
    ++StepCount;
    Move(World, EWhich::InGameTime, FixedDeltaTime);
}

void MAnimators::OnUpdate(MWorld& World, float)
{
    Eyes = MoveTemp(NextEyes);
    NextEyes.SetNum(0);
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
    FindMoving(World, Which, DeltaTime);
    if (!Moving.IsEmpty())
    {
        ENGINE_TRACE_SCOPE("Animators.Step");
        RunEach(Moving.Num(), [this, DeltaTime](int32 Index) { Step(Moving[Index], DeltaTime); });
    }
    for (FAnimatorMove& Each : Moving)
    {
        if (Each.bShows && !Each.Mesh.IsValid())
        {
            ShowPictures(Each);
        }
        if (Each.bHeld && !Each.Pose->Now.IsEmpty())
        {
            Each.Entity.FindOrAddComponent<FPoseComponent>().Nodes = Each.Pose->Now;
        }
        Calls.Append(MoveTemp(Each.Calls));
        Told.Append(MoveTemp(Each.Told));
    }
    Moving.SetNum(0);
    Tell(World, DeltaTime);
}

void MAnimators::FindMoving(MWorld& World, EWhich Which, float DeltaTime)
{
    ENGINE_TRACE_SCOPE("Animators.Find");
    World.Each<FAnimatorComponent>([this, Which](MEntity Entity, const FAnimatorComponent& Animator)
    {
        const bool bMoves = Which == EWhich::All || Animator.bIgnoreTimeScale == (Which == EWhich::InRealTime);
        if (bMoves && Entity.IsActive())
        {
            FAnimatorMove& Move = Moving.Emplace();
            Move.Entity = Entity;
            Move.Animator = &Animator;
        }
    });
    for (int32 Index = 0; Index < Moving.Num(); ++Index)
    {
        Moving[Index].Turn = StepCount + static_cast<uint32>(Index);
    }
    Moving.RemoveAll([this, DeltaTime](FAnimatorMove& Move) { return !Prepare(Move, DeltaTime); });
}

bool MAnimators::Prepare(FAnimatorMove& Move, float DeltaTime) const
{
    const MEntity Entity = Move.Entity;
    const FAnimatorComponent& Animator = *Move.Animator;
    Move.State = &Entity.FindOrAddComponent<FAnimatorStateComponent>();
    Move.Graph = Animator.Graph.IsValid() ? FAnimationGraphStates::FindOrMake(Entity) : nullptr;
    Move.SetId = Move.Graph == nullptr || Animator.Set.IsValid() ? Animator.Set : Move.Graph->Program->Source.Set;
    Move.Set = Move.Graph != nullptr || !Animator.Graph.IsValid() ? Sets->FindSet(Move.SetId) : nullptr;
    if (Move.Set == nullptr)
    {
        return false;
    }
    Move.Old = Move.State->Set == Move.SetId ? Move.Set : Sets->FindSet(Move.State->Set);
    if (!Move.Set->Model.IsValid())
    {
        return Sets->Prepare(*Move.Set, nullptr);
    }
    const FStaticMeshComponent* const Shown = Entity.FindComponent<FStaticMeshComponent>();
    Move.Mesh = Shown != nullptr && Sets->IsReady(*Move.Set) ? Sets->FindModel(Shown->Mesh) : nullptr;
    if (!Move.Mesh.IsValid() || !Sets->Prepare(*Move.Set, Move.Mesh))
    {
        return false;
    }
    Move.Pose = &Entity.FindOrAddComponent<FAnimatorPoseComponent>();
    if (Move.Pose->Mesh != Move.Mesh)
    {
        *Move.Pose = FAnimatorPoseComponent();
        Move.Pose->Mesh = Move.Mesh;
    }

    // What hangs from a bone has to be there in each step
    Move.bHeld = FBoneAttachments::HasAny(Entity);
    Move.bSeen = Shown->bVisible || Move.bHeld;
    if (const FTransformComponent* const Transform = Entity.FindComponent<FTransformComponent>(); Transform != nullptr && DeltaTime > 0.0f && !Eyes.IsEmpty() && !Move.bHeld && !Animator.bIgnoreTimeScale)
    {
        const FVector Scale = Transform->World.Scale;
        const float Size = (Move.Mesh->BoundsMax - Move.Mesh->BoundsMin).Length() * FMath::Max(FMath::Abs(Scale.X), FMath::Max(FMath::Abs(Scale.Y), FMath::Abs(Scale.Z)));
        Move.StepsBetween = Size > 0.0f ? FPoseRates::GetStepsBetween(FPoseRates::GetPixels(Eyes, Transform->World.Location, Size), DeltaTime) : 1;
    }
    return true;
}

void MAnimators::Step(FAnimatorMove& Move, float DeltaTime) const
{
    if (Move.Graph != nullptr)
    {
        StepGraph(Move, DeltaTime);
    }
    else
    {
        StepSequence(Move, DeltaTime);
    }
}

void MAnimators::ShowPictures(const FAnimatorMove& Move) const
{
    const FAnimationSet& Set = *Move.Set;
    const auto ShowOne = [this, &Move, &Set](MEntity Shown, FStringView Layer, bool bPart)
    {
        const FAnimatorPlay& Play = FAnimatorPlays::Find(*Move.State, Set, Layer);
        if (const FAnimationSequence* const Sequence = FAnimatorPlays::FindSequence(Set, Play))
        {
            Show(Shown, *Move.Animator, Set, *Sequence, Layer, Play.Direction, FAnimatorPlays::GetShare(Play), bPart);
        }
    };

    // Its own sprite is the first layer, unless it says which one it is
    const FAnimationLayerComponent* const Own = Move.Entity.FindComponent<FAnimationLayerComponent>();
    ShowOne(Move.Entity, Own != nullptr ? FStringView(Own->Layer) : FStringView(), false);
    if (Set.Layers.Num() > 1)
    {
        for (const MEntity Child : Move.Entity.GetChildren())
        {
            if (const FAnimationLayerComponent* const Layer = Child.FindComponent<FAnimationLayerComponent>(); Layer != nullptr && !Child.HasComponent<FAnimatorComponent>())
            {
                ShowOne(Child, Layer->Layer, true);
            }
        }
    }
}

void MAnimators::StepSequence(FAnimatorMove& Move, float DeltaTime) const
{
    const MEntity Entity = Move.Entity;
    const FAnimatorComponent& Animator = *Move.Animator;
    const FAnimationSet& Set = *Move.Set;
    FAnimatorStateComponent& State = *Move.State;
    const FAnimationSequence* const Wanted = Set.Sequences.IsEmpty() ? nullptr
        : Animator.Sequence.IsEmpty()                                ? &Set.Sequences[0]
                                                                     : FAnimationSets::FindSequence(Set, Animator.Sequence);
    FAnimationNotifyRun Run;
    Run.Entity = Entity;
    Run.Sequence = State.Main.Play.Sequence;
    Run.bMirror = State.Main.bMirror;
    const auto TellOf = [&Move, Entity](const FAnimationSequence& Sequence, EAnimatorTold What)
    {
        FAnimatorTold& Added = Move.Told.Emplace();
        Added.Entity = Entity;
        Added.Name = Sequence.Name;
        Added.What = What;
    };

    // Another sequence takes the place of the one that plays. One that the set does not have changes nothing
    const bool bStarts = Wanted != nullptr && (State.bRestart || State.Set != Animator.Set || State.Main.Play.Sequence != Wanted->Name);
    if (bStarts)
    {
        FSequencePlays::Close(State.Main.Play, Move.Old != nullptr ? FAnimationSets::FindSequence(*Move.Old, State.Main.Play.Sequence) : nullptr, Run, Move.Calls);
        State.Set = Animator.Set;
        State.bRestart = false;
        State.Main.From = IndexNone;
        State.Layers.Clear();
        State.Main.Play = FSequencePlays::Start(*Wanted, Sets->GetLength(Set, *Wanted), Animator.Speed < 0.0f);
        Run.Sequence = Wanted->Name;
        TellOf(*Wanted, EAnimatorTold::Started);
    }
    const FAnimationSequence* const Sequence = Wanted != nullptr ? Wanted : FAnimationSets::FindSequence(Set, State.Main.Play.Sequence);
    if (Sequence == nullptr)
    {
        return;
    }
    State.Main.Length = Sets->GetLength(Set, *Sequence);
    State.Main.Play.bLoop = Sequence->bLoop;
    State.Main.Speed = Animator.Speed;
    FAnimatorPlays::Turn(State.Main, *Sequence, Animator.Facing);
    Run.bMirror = State.Main.bMirror;
    if (Animator.bPlaying)
    {
        const int32 Rounds = State.Main.Play.Rounds;
        const bool bWasDone = State.Main.Play.bDone;
        const FSequencePicture* const Main = FAnimationSets::FindPicture(*Sequence, {}, State.Main.Direction);
        FSequencePlays::Advance(State.Main.Play, *Sequence, State.Main.Length, DeltaTime * Animator.Speed, Run, Main != nullptr ? Sets->FindFlipbook(Main->Flipbook) : nullptr, Move.Calls);
        if (State.Main.Play.Rounds != Rounds || State.Main.Play.bDone != bWasDone)
        {
            TellOf(*Sequence, State.Main.Play.bDone ? EAnimatorTold::Completed : EAnimatorTold::Looped);
        }
    }
    if (const TSharedPtr<const FSequenceClip> Clip = Move.Mesh.IsValid() ? Sets->FindClip(Set, *Sequence, Move.Mesh) : nullptr; Clip.IsValid())
    {
        TArray<FPoseStep> Steps;
        FPoseStep& Pose = Steps.Emplace();
        Pose.Clip = Clip;
        Pose.Time = State.Main.Play.Time;
        TakePose(Move, Steps, 0);
    }
    Move.bShows = true;
}

void MAnimators::StepGraph(FAnimatorMove& Move, float DeltaTime) const
{
    const MEntity Entity = Move.Entity;
    const FAnimatorComponent& Animator = *Move.Animator;
    FAnimatorStateComponent& State = *Move.State;
    FAnimationGraphStateComponent& Graph = *Move.Graph;
    if (Graph.Mesh != Move.Mesh)
    {
        // The recipes of another mesh do not fit this one
        FAnimationGraphStates::ForgetPoses(Graph);
        Graph.Mesh = Move.Mesh;
    }
    FAnimationNotifyRun Where;
    Where.Entity = Entity;
    Where.bMirror = State.Main.bMirror;
    if (State.Set != Move.SetId)
    {
        // The same sequences go on with the pictures of the new set
        if (Move.Old != nullptr)
        {
            MAnimationRun(Graph, *Move.Old, *Sets, Where, State.Main.Direction, Move.Calls, Move.Told).CloseNotifies();
        }
        State.Set = Move.SetId;
    }
    if (Animator.bPlaying || Graph.Step == 0)
    {
        const int32 FirstCall = Move.Calls.Num();
        FAnimationGraphStates::BeginStep(Graph, Entity);
        MAnimationRun(Graph, *Move.Set, *Sets, Where, State.Main.Direction, Move.Calls, Move.Told).Step(DeltaTime * FMath::Max(Animator.Speed, 0.0f));
        FAnimationGraphStates::EndStep(Graph, DeltaTime, Move.Calls, FirstCall);
    }

    FAnimatorPlays::Take(State, Graph, *Move.Set, Animator.Facing);
    if (Move.Mesh.IsValid())
    {
        TakePose(Move, Graph.Steps, Graph.Shown.Pose);
    }
    Move.bShows = true;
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

void MAnimators::TakePose(FAnimatorMove& Move, const TArray<FPoseStep>& Steps, int32 Place)
{
    FAnimatorPoseComponent& Pose = *Move.Pose;
    ++Pose.StepsPassed;
    const bool bWaits = Move.bSeen && !Pose.bDue && !Pose.Now.IsEmpty() && Pose.StepsPassed < Pose.StepsBetween;
    if (bWaits)
    {
        return;
    }
    if (!Steps.IsValidIndex(Place))
    {
        // A graph that shows nothing now keeps the pose that it is in
        Pose.Last = Pose.Now;
        return;
    }
    Pose.Steps.SetNum(0);
    (void)FPoseSteps::Copy(Steps, Place, Pose.Steps);
    Pose.bDue = true;
    if (!Move.bSeen)
    {
        return;
    }
    WorkPose(Pose);

    // Until its next turn, so that not all of a crowd take their poses in the same step
    Pose.StepsBetween = Move.StepsBetween - static_cast<int32>(Move.Turn % static_cast<uint32>(Move.StepsBetween));
}

void MAnimators::WorkPose(FAnimatorPoseComponent& Pose)
{
    Swap(Pose.Last, Pose.Now);
    FPoseSteps::Work(Pose.Steps, Pose.Steps.Num() - 1, *Pose.Mesh, Pose.Now);
    if (Pose.Last.Num() != Pose.Now.Num())
    {
        Pose.Last = Pose.Now;
    }
    Pose.bShown = Pose.bShown && Pose.Last == Pose.Now;
    Pose.bDue = false;
    Pose.StepsPassed = 0;
}

void MAnimators::RunEach(int32 Count, const TFunction<void(int32)>& Work) const
{
    const auto Run = [&Work](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Work(Index);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Count, AnimatorsPerJob, Run);
    }
    else
    {
        Run(0, Count, 0);
    }
}

void MAnimators::AddToView(MWorld&, FSceneView& View)
{
    FPoseEye& Eye = NextEyes.Emplace();
    Eye.Place = View.Eye;
    Eye.bPerspective = View.Projection == ECameraProjection::Perspective;
    const float Half = Eye.bPerspective ? View.GetTanHalfFieldOfView() : View.ViewSize * 0.5f;
    Eye.PixelsPerCentimeter = FPoseRates::ScreenLines * 0.5f / FMath::Max(Half, 1.0e-3f);
}

void MAnimators::OnOriginShifted(MWorld&, const FVector& Offset)
{
    for (TArray<FPoseEye>* const Each : {&Eyes, &NextEyes})
    {
        for (FPoseEye& Eye : *Each)
        {
            Eye.Place = Eye.Place - Offset;
        }
    }
}

void MAnimators::ShowPoses(MWorld& World)
{
    ENGINE_TRACE_SCOPE("Animators.Show");
    TArray<MEntity> Shown;
    TArray<FAnimatorPoseComponent*> Now;
    TArray<MEntity> Left;
    World.Each<FAnimatorPoseComponent>([&Shown, &Now, &Left](MEntity Entity, const FAnimatorPoseComponent& Pose)
    {
        const FStaticMeshComponent* const Mesh = Entity.HasComponent<FAnimatorComponent>() ? Entity.FindComponent<FStaticMeshComponent>() : nullptr;
        if (Mesh == nullptr)
        {
            Left.Add(Entity);
        }
        else if (Mesh->bVisible && (Pose.bDue || (!Pose.bShown && !Pose.Now.IsEmpty())))
        {
            Shown.Add(Entity);
            Now.Add(&Entity.EditComponent<FAnimatorPoseComponent>());
        }
    });
    TArray<TSharedPtr<const FMeshPose>> Poses;
    Poses.SetNum(Shown.Num());
    const float Blend = World.GetDrawnBlend();
    const auto Make = [&Shown, &Now, &Poses, Blend](int32 Index)
    {
        FAnimatorPoseComponent& Pose = *Now[Index];
        if (Pose.bDue)
        {
            // Nobody saw it until now, so there is nothing to come from
            WorkPose(Pose);
            Pose.Last = Pose.Now;
        }

        // An Animator in real time moves with the frames, not between steps
        const float Passed = (static_cast<float>(Pose.StepsPassed) + Blend) / static_cast<float>(Pose.StepsBetween);
        const float Share = Shown[Index].GetComponent<FAnimatorComponent>().bIgnoreTimeScale ? 1.0f : Passed;
        TArray<FTransform> Nodes;
        if (Share < 1.0f && !(Pose.Last == Pose.Now))
        {
            FPoseSteps::Blend(Pose.Last, Pose.Now, Share, Nodes);
        }
        else
        {
            Nodes = Pose.Now;
        }
        Poses[Index] = FMeshPoses::MakePose(Pose.Mesh, MoveTemp(Nodes));
    };
    RunEach(Shown.Num(), Make);
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        Now[Index]->bShown = Now[Index]->Last == Now[Index]->Now;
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
