#include "Flipbooks/MFlipbooks.h"

#include "Assets/MAssetManager.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "World/MWorld.h"

void MFlipbooks::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FFlipbookComponent>();
}

void MFlipbooks::RegisterSubsystem(MComponentRegistry& Types, MAssetManager& InAssets)
{
    Types.RegisterSubsystem<MFlipbooks>({
        .Group = ETickGroup::Late,
        .UsedWith = {&FReflection::GetStruct<FFlipbookComponent>()},
        .Create = [Assets = &InAssets]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MFlipbooks>(*Assets));
        },
    });
}

MFlipbooks::MFlipbooks(MAssetManager& InAssets)
    : Assets(InAssets)
{
}

void MFlipbooks::OnUpdate(MWorld& World, float DeltaTime)
{
    World.Each<FFlipbookComponent>([DeltaTime](MEntity Entity, const FFlipbookComponent& Player)
        {
        if (Player.bPlaying)
        {
            Entity.Edit<FFlipbookComponent>().Time += DeltaTime * Player.Speed;
        } });
    ShowFrames(World, Assets);
}

void MFlipbooks::ShowFrames(MWorld& World, MAssetManager& Assets)
{
    World.Each<FFlipbookComponent, FSpriteComponent>([&Assets](MEntity Entity, const FFlipbookComponent& Player, const FSpriteComponent& Sprite)
        {
        const FFlipbook* const Flipbook = Player.Flipbook.IsValid() ? Assets.FindFlipbook(Player.Flipbook) : nullptr;
        if (Flipbook == nullptr)
        {
            return;
        }

        // Only a new frame changes the sprite
        const FVector2 Position = FFlipbooks::GetFramePosition(*Flipbook, FFlipbooks::GetFrameAt(*Flipbook, Player.Time));
        if (Sprite.Texture != Flipbook->Texture || Sprite.RegionPosition != Position || Sprite.RegionSize != Flipbook->FrameSize)
        {
            FSpriteComponent& Shown = Entity.Edit<FSpriteComponent>();
            Shown.Texture = Flipbook->Texture;
            Shown.RegionPosition = Position;
            Shown.RegionSize = Flipbook->FrameSize;
        } });
}
