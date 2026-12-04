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
    case EAssetType::Widget:       return "Widget";
    case EAssetType::Style:        return "Style";
    case EAssetType::Flipbook:     return "Flipbook";
    case EAssetType::Mesh:         return "Mesh";
    }
    return "";
}

TOptional<EAssetType> FAssetTypes::FromName(FStringView Name)
{
    for (const EAssetType Type : {EAssetType::Texture, EAssetType::Font, EAssetType::Data, EAssetType::InputActions, EAssetType::Scene, EAssetType::Prefab, EAssetType::Sound, EAssetType::Widget, EAssetType::Style, EAssetType::Flipbook, EAssetType::Mesh})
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
    if (Extension.Equals("wav", ECaseSensitivity::Insensitive) || Extension.Equals("ogg", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Sound;
    }
    if (Extension.Equals("widget", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Widget;
    }
    if (Extension.Equals("style", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Style;
    }
    if (Extension.Equals("flipbook", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Flipbook;
    }
    if (Extension.Equals("gltf", ECaseSensitivity::Insensitive) || Extension.Equals("glb", ECaseSensitivity::Insensitive))
    {
        return EAssetType::Mesh;
    }
    return {};
}
