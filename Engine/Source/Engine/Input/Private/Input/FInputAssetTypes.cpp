#include "Input/FInputAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FInputAssetTypes::Register(MAssetTypes& AssetTypes)
{
    AssetTypes.Register({.Name = InputActions, .Extensions = {"input"}, .Label = "Input", .Noun = "input actions", .bTextReferences = true, .Icon = EUIIcon::Gamepad, .Hue = EUIHue::Orange, .Tone = EUITone::Warning, .Summary = "input contexts, actions and bindings", .Order = 7});
}
