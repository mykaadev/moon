#include "Flipbooks/MFlipbooks.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "World/MWorld.h"

void MFlipbooks::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FFlipbookComponent>();
}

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
    }
}

void MFlipbooks::ShowFrames(MWorld& World, MFlipbookLibrary& Library)
{
    const auto Show = [&Library](MEntity Entity, const FFlipbookComponent& Player, const FSpriteComponent& Sprite)
    {
        const FFlipbook* const Flipbook = Player.Flipbook.IsValid() ? Library.FindFlipbook(Player.Flipbook) : nullptr;
        if (Flipbook == nullptr)
        {
            return;
        }

        // Only a new frame changes the sprite
        const FVector2 Position = FFlipbooks::GetFramePosition(*Flipbook, FFlipbooks::GetFrameAt(*Flipbook, Player.Time));
        if (Sprite.Texture != Flipbook->Texture || Sprite.RegionPosition != Position || Sprite.RegionSize != Flipbook->FrameSize)
        {
            FSpriteComponent& Shown = Entity.EditComponent<FSpriteComponent>();
            Shown.Texture = Flipbook->Texture;
            Shown.RegionPosition = Position;
            Shown.RegionSize = Flipbook->FrameSize;
        }
    };
    World.Each<FFlipbookComponent, FSpriteComponent>(Show);
}
