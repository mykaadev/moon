#include "Thumbnails/Library/FAssetKinds.h"

#include "Assets/Library/FAssetTypes.h"
#include "UI/Data/FUIStyle.h"
#include "UI/Widgets/SUI.h"

FColor FAssetKinds::GetColor(EAssetType Type)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    switch (Type)
    {
    case EAssetType::Scene:        return Colors.KindScene;
    case EAssetType::Prefab:       return Colors.Prefab;
    case EAssetType::Texture:      return Colors.KindTexture;
    case EAssetType::Flipbook:     return Colors.KindFlipbook;
    case EAssetType::Sound:        return Colors.KindSound;
    case EAssetType::Font:         return Colors.KindFont;
    case EAssetType::Data:         return Colors.KindData;
    case EAssetType::InputActions: return Colors.KindInput;
    case EAssetType::Widget:       return Colors.KindWidget;
    case EAssetType::Style:        return Colors.KindStyle;
    case EAssetType::Mesh:         return Colors.KindMesh;
    }
    return Colors.EntityOther;
}

FColor FAssetKinds::GetBackground(EAssetType Type)
{
    // The kind's color, a sixth of the way from the panel's dark
    return FColor::Lerp(FColor::FromHex(0x15181D), GetColor(Type), 0.16f);
}

EUIIcon FAssetKinds::GetIcon(EAssetType Type)
{
    switch (Type)
    {
    case EAssetType::Scene:        return EUIIcon::Scene;
    case EAssetType::Prefab:       return EUIIcon::Prefab;
    case EAssetType::Texture:      return EUIIcon::Sprite;
    case EAssetType::Flipbook:     return EUIIcon::Film;
    case EAssetType::Sound:        return EUIIcon::Sound;
    case EAssetType::Font:         return EUIIcon::Type;
    case EAssetType::Data:         return EUIIcon::Braces;
    case EAssetType::InputActions: return EUIIcon::Gamepad;
    case EAssetType::Widget:       return EUIIcon::LayoutPanel;
    case EAssetType::Style:        return EUIIcon::Palette;
    case EAssetType::Mesh:         return EUIIcon::Package;
    }
    return EUIIcon::File;
}

FStringView FAssetKinds::GetName(EAssetType Type)
{
    return Type == EAssetType::InputActions ? FStringView("Input") : FAssetTypes::GetName(Type);
}
