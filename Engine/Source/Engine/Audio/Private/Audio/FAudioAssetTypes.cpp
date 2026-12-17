#include "Audio/FAudioAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FAudioAssetTypes::Register(MAssetTypes& AssetTypes)
{
    FAssetTypeDesc SoundDesc;
    SoundDesc.Name = Sound;
    SoundDesc.Extensions = {"wav", "ogg"};
    SoundDesc.Icon = EUIIcon::Music;
    SoundDesc.Hue = EUIHue::Violet;
    SoundDesc.Tone = EUITone::Accent;
    SoundDesc.Order = 4;
    AssetTypes.Register(SoundDesc);
}
