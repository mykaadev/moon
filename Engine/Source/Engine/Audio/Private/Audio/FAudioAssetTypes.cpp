#include "Audio/FAudioAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FAudioAssetTypes::Register(MAssetTypes& AssetTypes)
{
    AssetTypes.Register({.Name = Sound, .Extensions = {"wav", "ogg"}, .Icon = EUIIcon::Music, .Hue = EUIHue::Violet, .Tone = EUITone::Accent, .Order = 4});
}
