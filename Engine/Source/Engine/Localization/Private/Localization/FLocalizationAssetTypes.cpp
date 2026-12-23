#include "Localization/FLocalizationAssetTypes.h"

#include "Assets/MAssetTypes.h"

void FLocalizationAssetTypes::Register(MAssetTypes& AssetTypes)
{
    FAssetTypeDesc LanguageDesc;
    LanguageDesc.Name = Language;
    LanguageDesc.Extensions = {"language"};
    LanguageDesc.bTextReferences = true;
    LanguageDesc.Icon = EUIIcon::BookOpen;
    LanguageDesc.Hue = EUIHue::Mint;
    LanguageDesc.Summary = "the texts of the game in one language";
    LanguageDesc.Order = 10;
    LanguageDesc.NewText = FStringView("[Language]\nCode = \"fr\"\nName = \"Français\"\n");
    AssetTypes.Register(LanguageDesc);
}
