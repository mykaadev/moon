#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"

// An image in GPU memory, ready to draw
class MTexture final
{
public: // Functions
    /** Releases the GPU image */
    ~MTexture();

    MTexture(const MTexture&) = delete;
    MTexture& operator=(const MTexture&) = delete;

    /** Width and height, in pixels */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** Swaps GPU image and size with Other, so holders show the new image */
    void SwapImage(MTexture& Other);

    /** True when its pixels stay sharp squares where it draws larger than it is */
    [[nodiscard]] bool HasSharpPixels() const;

    /** The handle that the UI draws this texture with, as in SUI::Image; 0, with an error in the log, when the UI has no room for it */
    [[nodiscard]] uint64 GetUITextureId() const;

private:
    // The renderer creates textures and draws them; its meshes' materials read them
    friend class MRenderer;
    friend class FStaticMeshes;

    /** Constructor */
    MTexture(class MVulkanAssetStore& InStore, TUniquePtr<struct FVulkanImage> InImage, FVector2 InSize);

private: // Variables
    /** The store that releases the image */
    class MVulkanAssetStore* Store = nullptr;

    /** The GPU image */
    TUniquePtr<struct FVulkanImage> Image;

    /** Width and height, in pixels */
    FVector2 Size;

    /** True after the log said that the UI has no room for it, as the UI asks again in each frame */
    mutable bool bToldNoUIRoom = false;
};

// A reference to a texture holds a Texture asset
template <>
struct TAssetTypeName<MTexture>
{
    static constexpr FName Name = FAssetsAssetTypes::Texture;
};
