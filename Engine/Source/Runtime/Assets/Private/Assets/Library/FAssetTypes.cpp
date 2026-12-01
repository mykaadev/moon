#include "Assets/Library/FAssetTypes.h"

FStringView FAssetTypes::GetName(EAssetType Type)
{
    switch (Type)
    {
    case EAssetType::Texture:      return "Texture";
    case EAssetType::Font:         return "Font";
    case EAssetType::Data:         return "Data";
    case EAssetType::InputActions: return "InputActions";
    case EAssetType::Scene:        return "Scene";
    case EAssetType::Prefab:       return "Prefab";
    case EAssetType::Sound:        return "Sound";
    }
    return "";
}

TOptional<EAssetType> FAssetTypes::FromName(FStringView Name)
{
    for (const EAssetType Type : {EAssetType::Texture, EAssetType::Font, EAssetType::Data, EAssetType::InputActions, EAssetType::Scene, EAssetType::Prefab, EAssetType::Sound})
    {
        if (Name.Equals(GetName(Type), ECaseSensitivity::Insensitive))
        {
            return Type;
        }
    }
    return {};
}

TOptional<EAssetType> FAssetTypes::FromFileExtension(FStringView Extension)
{
    if (Extension.Equals("png", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Texture;
    }
    if (Extension.Equals("ttf", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Font;
    }
    if (Extension.Equals("toml", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Data;
    }
    if (Extension.Equals("input", ECaseSensitivity::Insensitive))
    {
        return EAssetType::InputActions;
    }
    if (Extension.Equals("scene", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Scene;
    }
    if (Extension.Equals("prefab", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Prefab;
    }
    if (Extension.Equals("wav", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Sound;
    }
    return {};
}
