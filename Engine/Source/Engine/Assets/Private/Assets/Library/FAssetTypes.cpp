#include "Assets/Library/FAssetTypes.h"

// An asset type with its name in .meta files and the extensions of its source files
struct FAssetTypeInfo final
{
    /** The type */
    EAssetType Type = EAssetType::Data;

    /** Its name */
    FStringView Name;

    /** The extensions of its source files, without the dot; the second may be empty */
    FStringView Extensions[2];
};

// Every asset type, in the order of the enum
static constexpr FAssetTypeInfo AssetTypes[] = {
    {EAssetType::Texture, "Texture", {"png", ""}},
    {EAssetType::Font, "Font", {"ttf", ""}},
    {EAssetType::Data, "Data", {"toml", ""}},
    {EAssetType::InputActions, "InputActions", {"input", ""}},
    {EAssetType::Scene, "Scene", {"scene", ""}},
    {EAssetType::Prefab, "Prefab", {"prefab", ""}},
    {EAssetType::Sound, "Sound", {"wav", "ogg"}},
    {EAssetType::Widget, "Widget", {"widget", ""}},
    {EAssetType::Style, "Style", {"style", ""}},
    {EAssetType::Flipbook, "Flipbook", {"flipbook", ""}},
    {EAssetType::Mesh, "Mesh", {"gltf", "glb"}},
};

// A new asset type needs its row here, in its place
static_assert(std::size(AssetTypes) == std::meta::enumerators_of(^^EAssetType).size());
static_assert(
    []
{
    for (std::size_t Index = 0; Index < std::size(AssetTypes); ++Index)
    {
        if (AssetTypes[Index].Type != static_cast<EAssetType>(Index))
        {
            return false;
        }
    }
    return true;
}());

FStringView FAssetTypes::GetName(EAssetType Type)
{
    for (const FAssetTypeInfo& Info : AssetTypes)
    {
        if (Info.Type == Type)
        {
            return Info.Name;
        }
    }
    return "";
}

TOptional<EAssetType> FAssetTypes::FromName(FStringView Name)
{
    for (const FAssetTypeInfo& Info : AssetTypes)
    {
        if (Name.Equals(Info.Name, ECaseSensitivity::Insensitive))
        {
            return Info.Type;
        }
    }
    return {};
}

TOptional<EAssetType> FAssetTypes::FromFileExtension(FStringView Extension)
{
    for (const FAssetTypeInfo& Info : AssetTypes)
    {
        for (const FStringView Known : Info.Extensions)
        {
            if (!Known.IsEmpty() && Extension.Equals(Known, ECaseSensitivity::Insensitive))
            {
                return Info.Type;
            }
        }
    }
    return {};
}
