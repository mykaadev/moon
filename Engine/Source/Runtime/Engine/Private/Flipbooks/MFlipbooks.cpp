#include "Flipbooks/MFlipbooks.h"

#include "Assets/MAssetManager.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "World/MWorld.h"

void MFlipbooks::RegisterModule(MComponentRegistry& Types, MAssetManager* InAssets)
{
    Types.Register<FFlipbookComponent>();
    if (InAssets == nullptr)
    {
        return;
    }
    Types.RegisterSubsystem<MFlipbooks>({
        .Group = ETickGroup::Late,
        .UsedWith = {&FReflection::GetStruct<FFlipbookComponent>()},
        .Create = [InAssets]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MFlipbooks>(*InAssets));
        },
    });
}

MFlipbooks::MFlipbooks(MAssetManager& InAssets)
    : Assets(InAssets)
{
}

void MFlipbooks::OnUpdate(MWorld& World, float DeltaTime)
{
    World.Each<FFlipbookComponent>([DeltaTime](MEntity, FFlipbookComponent& Player)
    {
        if (Player.bPlaying)
        {
            Player.Time += DeltaTime * Player.Speed;
        }
    });
    ShowFrames(World, Assets);
}

void MFlipbooks::ShowFrames(MWorld& World, MAssetManager& Assets)
{
    World.Each<FFlipbookComponent, FSpriteComponent>([&Assets](MEntity, const FFlipbookComponent& Player, FSpriteComponent& Sprite)
    {
        const FFlipbook* const Flipbook = Player.Flipbook.IsValid() ? Assets.FindFlipbook(Player.Flipbook) : nullptr;
        if (Flipbook == nullptr)
        {
            return;
        }
        Sprite.Texture = Flipbook->Texture;
        Sprite.RegionPosition = FFlipbooks::GetFramePosition(*Flipbook, FFlipbooks::GetFrameAt(*Flipbook, Player.Time));
        Sprite.RegionSize = Flipbook->FrameSize;
    });
}
