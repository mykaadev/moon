#include "Animators/MAnimators.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FSequencePlays.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "World/MWorld.h"

void MAnimators::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&FReflection::GetStruct<FAnimatorComponent>()};
    Types.RegisterSubsystem<MAnimators>(MoveTemp(Type));
}

void MAnimators::Initialize(MSession& Session)
{
    Sets = Session.FindSubsystem<MAnimationSets>();
}

void MAnimators::OnStart(MWorld& World)
{
    OnFixedUpdate(World, 0.0f);
}

void MAnimators::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    if (Sets == nullptr)
    {
        return;
    }
    const auto Move = [this, FixedDeltaTime](MEntity Entity, const FAnimatorComponent& Animator)
    {
        if (Entity.IsActive())
        {
            Step(Entity, Animator, FixedDeltaTime);
        }
    };
    World.Each<FAnimatorComponent>(Move);
    Tell(World, FixedDeltaTime);
}

void MAnimators::Step(MEntity Entity, const FAnimatorComponent& Animator, float DeltaTime)
{
    FAnimatorStateComponent& State = Entity.FindOrAddComponent<FAnimatorStateComponent>();
    const FAnimationSet* const Set = Sets->FindSet(Animator.Set);
    const FAnimationSequence* const Wanted = Set == nullptr || Set->Sequences.IsEmpty() ? nullptr
        : Animator.Sequence.IsEmpty()                                                   ? &Set->Sequences[0]
                                                                                        : FAnimationSets::FindSequence(*Set, Animator.Sequence);
    FAnimationNotifyRun Run;
    Run.Entity = Entity;
    Run.Sequence = State.Play.Sequence;
    Run.bMirror = State.bMirror;

    // Another sequence takes the place of the one that plays. One that the set does not have changes nothing
    const bool bStarts = Wanted != nullptr && (State.bRestart || State.Set != Animator.Set || State.Play.Sequence != Wanted->Name);
    if (bStarts)
    {
        const FAnimationSet* const Old = Sets->FindSet(State.Set);
        FSequencePlays::Close(State.Play, Old != nullptr ? FAnimationSets::FindSequence(*Old, State.Play.Sequence) : nullptr, Run, Calls);
        State.Set = Animator.Set;
        State.bRestart = false;
        State.Play = FSequencePlays::Start(*Wanted, Sets->GetLength(*Wanted), Animator.Speed < 0.0f);
        Run.Sequence = Wanted->Name;
        FTold& New = Told.Emplace();
        New.Entity = Entity;
        New.Sequence = Wanted->Name;
    }
    const FAnimationSequence* const Sequence = Wanted != nullptr || Set == nullptr ? Wanted : FAnimationSets::FindSequence(*Set, State.Play.Sequence);
    if (Sequence == nullptr)
    {
        return;
    }
    const float Length = Sets->GetLength(*Sequence);
    State.Length = Length;
    State.Direction = FAnimationSets::FindDirection(*Sequence, Animator.Facing, State.Direction);
    const FSequencePicture* const Main = FAnimationSets::FindPicture(*Sequence, {}, State.Direction);
    Run.bMirror = Main != nullptr && Main->bMirror;
    State.bMirror = Run.bMirror;
    const int32 Rounds = State.Play.Rounds;
    const bool bWasDone = State.Play.bDone;
    if (Animator.bPlaying)
    {
        FSequencePlays::Advance(State.Play, *Sequence, Length, DeltaTime * Animator.Speed, Run, Main != nullptr ? Sets->FindFlipbook(Main->Flipbook) : nullptr, Calls);
    }
    if (State.Play.Rounds != Rounds || State.Play.bDone != bWasDone)
    {
        FTold& Ended = Told.Emplace();
        Ended.Entity = Entity;
        Ended.Sequence = Sequence->Name;
        Ended.What = State.Play.bDone ? ETold::Completed : ETold::Looped;
    }

    // Its own sprite is the first layer, unless it says which one it is
    const float Share = Length > 0.0f ? State.Play.Time / Length : 0.0f;
    const FAnimationLayerComponent* const Own = Entity.FindComponent<FAnimationLayerComponent>();
    Show(Entity, Animator, *Set, *Sequence, Own != nullptr ? FStringView(Own->Layer) : FStringView(), State.Direction, Share, IndexNone);
    if (Set->Layers.Num() > 1)
    {
        const FSpriteComponent* const Sprite = Entity.FindComponent<FSpriteComponent>();
        const int32 BaseOrder = Sprite != nullptr ? Sprite->DrawOrder : 0;
        for (const MEntity Child : Entity.GetChildren())
        {
            if (const FAnimationLayerComponent* const Layer = Child.FindComponent<FAnimationLayerComponent>(); Layer != nullptr && !Child.HasComponent<FAnimatorComponent>())
            {
                Show(Child, Animator, *Set, *Sequence, Layer->Layer, State.Direction, Share, BaseOrder);
            }
        }
    }
}

const FSequencePicture* MAnimators::Show(MEntity Entity, const FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence, FStringView Layer,
    int32 Direction, float Share, int32 BaseOrder) const
{
    const FSpriteComponent* const Sprite = Entity.FindComponent<FSpriteComponent>();
    if (Sprite == nullptr)
    {
        return nullptr;
    }
    FSpriteComponent Shown = *Sprite;
    const FSequencePicture* const Picture = ShowLayer(Animator, Set, Sequence, Layer, Direction, Share, *Sets, Shown);
    if (BaseOrder != IndexNone)
    {
        // Each layer lies over those before it
        const int32 Place = Set.Layers.IndexOfByPredicate([Layer](const FString& Name) { return Name == Layer; });
        Shown.DrawOrder = BaseOrder + FMath::Max(Place, 0) + (Picture != nullptr ? Picture->Order : 0);
    }

    // Only a new picture changes the sprite
    if (Shown.Texture != Sprite->Texture || Shown.Piece != Sprite->Piece || Shown.bMirror != Sprite->bMirror || Shown.Offset != Sprite->Offset || Shown.DrawOrder != Sprite->DrawOrder
        || Shown.bSizeFromPiece != Sprite->bSizeFromPiece)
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

void MAnimators::Tell(MWorld& World, float DeltaTime)
{
    const auto Fire = [&World](MEntity Entity, const FString& Name, TBehaviorEvent<const FString&> FAnimatorEvents::* Event)
    {
        if (const FAnimatorEvents* const Events = Entity.IsValid() ? Entity.FindComponent<FAnimatorEvents>() : nullptr)
        {
            (Events->*Event).Broadcast(World, Name);
        }
    };
    for (const FTold& Each : Told)
    {
        if (Each.What == ETold::Started)
        {
            Fire(Each.Entity, Each.Sequence, &FAnimatorEvents::OnStarted);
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
    for (const FTold& Each : Told)
    {
        if (Each.What != ETold::Started)
        {
            Fire(Each.Entity, Each.Sequence, Each.What == ETold::Looped ? &FAnimatorEvents::OnLooped : &FAnimatorEvents::OnCompleted);
        }
    }
    Calls.SetNum(0);
    Told.SetNum(0);
}
