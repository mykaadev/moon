#include "Content/Library/FMoonMinerContents.h"

#include "Assets/MAssetManager.h"
#include "Audio/MSound.h"
#include "Rendering/MTexture.h"
#include "Run/Components/MiningComponents.h"

TResult<FMoonMinerContent> FMoonMinerContents::Load(MAssetManager& Assets, const FMoonMinerViewComponent& View)
{
    TResult<TSharedPtr<MTexture>> Arrow = Assets.LoadTexture(View.Arrow.Id);
    if (Arrow.IsError())
    {
        return MakeError("The view's arrow: {}", Arrow.GetError().Message);
    }
    FMoonMinerContent Content;
    Content.Arrow = Arrow.GetValue();

    TSharedPtr<MSound>* const Sounds[] = {&Content.StartSound, &Content.OverSound};
    const FAssetId SoundIds[] = {View.StartSound.Sound.Id, View.OverSound.Sound.Id};
    for (int32 Index = 0; Index < 2; ++Index)
    {
        TResult<TSharedPtr<MSound>> Sound = Assets.LoadSound(SoundIds[Index]);
        if (Sound.IsError())
        {
            return MakeError("The view's sounds: {}", Sound.GetError().Message);
        }
        *Sounds[Index] = Sound.GetValue();
    }
    return Content;
}
