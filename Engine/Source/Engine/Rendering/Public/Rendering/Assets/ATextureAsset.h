#pragma once

#include "Assets/Types/FAssetsAssetTypes.h"
#include "Assets/Types/TAssetRef.h"
#include "Core/CoreMinimal.h"

// An image in GPU memory, ready to draw
class ATextureAsset final
{
public: // Functions
    /** Releases the GPU image */
    ~ATextureAsset();

    ATextureAsset(const ATextureAsset&) = delete;
    ATextureAsset& operator=(const ATextureAsset&) = delete;

    /** Width and height, in pixels */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** Swaps GPU image, size and normal map with Other, so holders show the new image */
    void SwapImage(ATextureAsset& Other);

    /** True when its pixels stay sharp squares where it draws larger than it is */
    [[nodiscard]] bool HasSharpPixels() const;

    /** The texture that holds the bumps of what it shows, for the lights of a 2D scene; none for a flat picture */
    [[nodiscard]] FAssetId GetNormalMap() const { return NormalMap; }

    /** The handle that the UI draws this texture with, as in LUILibrary::Image; 0, with an error in the log, when the UI has no room for it */
    [[nodiscard]] uint64 GetUITextureId() const;

private:
    // The renderer creates textures and draws them; its meshes' materials read them
    friend class MRenderer;
    friend class LStaticMeshesLibrary;

    /** Constructor */
    ATextureAsset(class MVulkanAssetStore& InStore, TUniquePtr<struct FVulkanImage> InImage, FVector2 InSize);

private: // Variables
    /** The store that releases the image */
    class MVulkanAssetStore* Store = nullptr;

    /** The GPU image */
    TUniquePtr<struct FVulkanImage> Image;

    /** Width and height, in pixels */
    FVector2 Size;

    /** The texture that holds its bumps */
    FAssetId NormalMap;

    /** True after the log said that the UI has no room for it, as the UI asks again in each frame */
    mutable bool bToldNoUIRoom = false;
};

// A reference to a texture holds a Texture asset
template <>
struct TAssetTypeName<ATextureAsset>
{
    static constexpr FName Name = FAssetsAssetTypes::Texture;
};
