#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"

// An image in GPU memory, ready to draw. The renderer creates textures; game code gets
// them from the render assets
//
//     TResult<TSharedPtr<MTexture>> Ship = Application.GetSubsystem<MRenderAssets>().LoadTexture(ShipId);
class MTexture final
{
public: // Functions
    /** Releases the GPU image */
    ~MTexture();

    MTexture(const MTexture&) = delete;
    MTexture& operator=(const MTexture&) = delete;

    /** Width and height, in pixels */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /**
     * Takes Other's GPU image and size, and gives Other this one's, so everything that holds this texture shows the new
     * image, as after its file changed
     */
    void SwapImage(MTexture& Other);

    /** True when its pixels stay sharp squares where it draws larger than it is */
    [[nodiscard]] bool HasSharpPixels() const;

    /** The handle that the UI draws this texture with, as in SUI::Image */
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
};

// A reference to a texture holds a Texture asset
template <>
struct TAssetTypeName<MTexture>
{
    static constexpr FName Name = FAssetsAssetTypes::Texture;
};
