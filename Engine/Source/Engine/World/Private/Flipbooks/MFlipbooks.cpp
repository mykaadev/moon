#include "Flipbooks/MFlipbooks.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "World/MWorld.h"

void MFlipbooks::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&FReflection::GetStruct<FFlipbookComponent>()};
    Types.RegisterSubsystem<MFlipbooks>(MoveTemp(Type));
}

void MFlipbooks::Initialize(MSession& Session)
{
    Library = Session.FindSubsystem<MFlipbookLibrary>();
}

void MFlipbooks::OnUpdate(MWorld& World, float DeltaTime)
{
    const auto Play = [DeltaTime](MEntity Entity, const FFlipbookComponent& Player)
    {
        if (Player.bPlaying)
        {
            Entity.EditComponent<FFlipbookComponent>().Time += DeltaTime * Player.Speed;
        }
    };
    World.Each<FFlipbookComponent>(Play);
    if (Library != nullptr)
    {
        ShowFrames(World, *Library);
        FireEvents(World, DeltaTime);
    }
}

void MFlipbooks::FireEvents(MWorld& World, float DeltaTime)
{
    // The events run after the walk, as they may add and remove entities
    Waiting.SetNum(0);
    const auto Collect = [this, DeltaTime](MEntity Entity, const FFlipbookComponent& Player, const FFlipbookEvents& Events)
    {
        // No frame starts while the time stands still, also not the first one
        const float Moved = DeltaTime * Player.Speed;
        const bool bMoves = Player.bPlaying && Moved > 0.0f;
        const FFlipbook* const Flipbook = bMoves && !Events.OnFrameEvent.IsEmpty() ? Library->FindFlipbook(Player.Flipbook) : nullptr;
        if (Flipbook == nullptr)
        {
            return;
        }
        const float Before = Player.Time - Moved;
        const int32 Last = FFlipbooks::GetStepAt(*Flipbook, Player.Time);
        const int32 First = Before <= 0.0f ? 0 : FFlipbooks::GetStepAt(*Flipbook, Before) + 1;

        // One round has every event, however long the step was
        for (int32 Step = FMath::Max(First, Last - FFlipbooks::GetStepCount(*Flipbook) + 1); Step <= Last; ++Step)
        {
            if (const FStringView Event = FFlipbooks::GetEventAtStep(*Flipbook, Step); !Event.IsEmpty())
            {
                FWaitingEvent& Added = Waiting.Emplace();
                Added.Entity = Entity;
                Added.Name = FString(Event);
            }
        }
    };
    World.Each<FFlipbookComponent, FFlipbookEvents>(Collect);
    for (const FWaitingEvent& Event : Waiting)
    {
        if (const FFlipbookEvents* const Events = Event.Entity.IsValid() ? Event.Entity.FindComponent<FFlipbookEvents>() : nullptr)
        {
            Events->OnFrameEvent.Broadcast(World, Event.Name);
        }
    }
}

void MFlipbooks::ShowFrames(MWorld& World, MFlipbookLibrary& Library)
{
    const auto Show = [&Library](MEntity Entity, const FFlipbookComponent& Player, const FSpriteComponent& Sprite)
    {
        const FFlipbook* const Flipbook = Player.Flipbook.IsValid() ? Library.FindFlipbook(Player.Flipbook) : nullptr;
        const int32 Frame = Flipbook != nullptr ? FFlipbooks::GetFrameAt(*Flipbook, Player.Time) : IndexNone;
        if (Frame == IndexNone)
        {
            return;
        }

        // Only a new frame changes the sprite
        const FString& Piece = Flipbook->Frames[Frame].Piece;
        if (Sprite.Texture != Flipbook->Texture || Sprite.Piece != Piece)
        {
            FSpriteComponent& Shown = Entity.EditComponent<FSpriteComponent>();
            Shown.Texture = Flipbook->Texture;
            Shown.Piece = Piece;
        }
    };
    World.Each<FFlipbookComponent, FSpriteComponent>(Show);
}
