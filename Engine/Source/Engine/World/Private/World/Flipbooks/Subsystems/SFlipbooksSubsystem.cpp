#include "World/Flipbooks/Subsystems/SFlipbooksSubsystem.h"

#include "World/Components/CSpriteComponent.h"
#include "World/Flipbooks/Components/CFlipbookComponent.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Flipbooks/Types/FFlipbookEvents.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

void SFlipbooksSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CFlipbookComponent>()};
    Types.RegisterSubsystem<SFlipbooksSubsystem>(MoveTemp(Type));
}

void SFlipbooksSubsystem::Initialize(MSession& Session)
{
    Library = Session.FindSubsystem<SFlipbookLibrarySubsystem>();
}

void SFlipbooksSubsystem::OnUpdate(MWorld& World, float DeltaTime)
{
    const auto Play = [DeltaTime](FEntity Entity, const CFlipbookComponent& Player)
    {
        if (Player.bPlaying)
        {
            Entity.EditComponent<CFlipbookComponent>().Time += DeltaTime * Player.Speed;
        }
    };
    World.Each<CFlipbookComponent>(Play);
    if (Library != nullptr)
    {
        ShowFrames(World, *Library);
        FireEvents(World, DeltaTime);
    }
}

void SFlipbooksSubsystem::FireEvents(MWorld& World, float DeltaTime)
{
    // The events run after the walk, as they may add and remove entities
    Waiting.SetNum(0);
    const auto Collect = [this, DeltaTime](FEntity Entity, const CFlipbookComponent& Player, const FFlipbookEvents& Events)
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
        const int32 Last = LFlipbooksLibrary::GetStepAt(*Flipbook, Player.Time);
        const int32 First = Before <= 0.0f ? 0 : LFlipbooksLibrary::GetStepAt(*Flipbook, Before) + 1;

        // One round has every event, however long the step was
        for (int32 Step = LMathLibrary::Max(First, Last - LFlipbooksLibrary::GetStepCount(*Flipbook) + 1); Step <= Last; ++Step)
        {
            if (const FStringView Event = LFlipbooksLibrary::GetEventAtStep(*Flipbook, Step); !Event.IsEmpty())
            {
                FWaitingEvent& Added = Waiting.Emplace();
                Added.Entity = Entity;
                Added.Name = FString(Event);
            }
        }
    };
    World.Each<CFlipbookComponent, FFlipbookEvents>(Collect);
    for (const FWaitingEvent& Event : Waiting)
    {
        if (const FFlipbookEvents* const Events = Event.Entity.IsValid() ? Event.Entity.FindComponent<FFlipbookEvents>() : nullptr)
        {
            Events->OnFrameEvent.Broadcast(World, Event.Name);
        }
    }
}

void SFlipbooksSubsystem::ShowFrames(MWorld& World, SFlipbookLibrarySubsystem& Library)
{
    const auto Show = [&Library](FEntity Entity, const CFlipbookComponent& Player, const CSpriteComponent& Sprite)
    {
        const FFlipbook* const Flipbook = Player.Flipbook.IsValid() ? Library.FindFlipbook(Player.Flipbook) : nullptr;
        const int32 Frame = Flipbook != nullptr ? LFlipbooksLibrary::GetFrameAt(*Flipbook, Player.Time) : IndexNone;
        if (Frame == IndexNone)
        {
            return;
        }

        // Only a new frame changes the sprite
        const FString& Piece = Flipbook->Frames[Frame].Piece;
        if (Sprite.Texture != Flipbook->Texture || Sprite.Piece != Piece)
        {
            CSpriteComponent& Shown = Entity.EditComponent<CSpriteComponent>();
            Shown.Texture = Flipbook->Texture;
            Shown.Piece = Piece;
        }
    };
    World.Each<CFlipbookComponent, CSpriteComponent>(Show);
}
