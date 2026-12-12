#include "Input/FInputAssetKinds.h"

#include "Assets/MAssetKinds.h"

void FInputAssetKinds::Register(MAssetKinds& Kinds)
{
    Kinds.Register({.Name = InputActions, .Extensions = {"input"}, .Label = "Input", .Noun = "input actions", .bTextReferences = true, .Icon = EUIIcon::Gamepad, .Hue = EUIHue::Orange, .Tone = EUITone::Warning, .Summary = "input contexts, actions and bindings", .Order = 7});
}
