#include "Audio/FAudioAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FAudioAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = Sound, .Extensions = {"wav", "ogg"}, .Icon = EUIIcon::Music, .Hue = EUIHue::Violet, .Tone = EUITone::Accent, .Order = 4});
}
