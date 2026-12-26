#include "Input/Types/FInputAssetTypes.h"

#include "Assets/Registries/MAssetTypeRegistry.h"

void FInputAssetTypes::Register(MAssetTypeRegistry& AssetTypes)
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
    InputDesc.NewText = FStringView("[Contexts.Play]\n");
    AssetTypes.Register(InputDesc);
}
