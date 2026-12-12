#include "Input/FInputAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FInputAssetTypes::Register(MAssetTypes& AssetTypes)
{
    FAssetTypeDesc InputDesc;
    InputDesc.Name = InputActions;
    InputDesc.Extensions = {"input"};
    InputDesc.Label = "Input";
    InputDesc.Noun = "input actions";
    InputDesc.bTextReferences = true;
    InputDesc.Icon = EUIIcon::Gamepad;
    InputDesc.Hue = EUIHue::Orange;
    InputDesc.Tone = EUITone::Warning;
    InputDesc.Summary = "input contexts, actions and bindings";
    InputDesc.Order = 7;
    AssetTypes.Register(InputDesc);
}
