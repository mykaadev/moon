#include "Audio/Types/FAudioAssetTypes.h"

#include "Assets/Registries/MAssetTypeRegistry.h"

void FAudioAssetTypes::Register(MAssetTypeRegistry& AssetTypes)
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
