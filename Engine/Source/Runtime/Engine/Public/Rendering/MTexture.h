#pragma once

#include "Assets/TAssetRef.h"
#include "CoreMinimal.h"

// An image in GPU memory, ready to draw. The renderer creates textures; game code gets
// them from the asset manager
//
//     TResult<TSharedPtr<MTexture>> Ship = Application.GetAssets().LoadTexture(ShipId);
class MTexture final
{
public: // Functions
    /** Releases the GPU image */
    ~MTexture();

    MTexture(const MTexture&) = delete;
    MTexture& operator=(const MTexture&) = delete;

    /** Width and height, in pixels */
    [[nodiscard]] FVector2 GetSize() const { return Size; }

    /** Takes Other's GPU image and size, and gives Other this one's, so everything that holds this texture shows the new image, as after its file changed */
    void SwapImage(MTexture& Other)
    {
        Swap(SdlTexture, Other.SdlTexture);
        Swap(Size, Other.Size);
    }

    /** The handle that the UI draws this texture with, as in SUI::Image */
    [[nodiscard]] uint64 GetUITextureId() const { return reinterpret_cast<uint64>(SdlTexture); }

private:
    // The renderer creates textures and draws them
    friend class MRenderer;

    /** Constructor */
    MTexture(struct SDL_Texture& InSdlTexture, FVector2 InSize);

private: // Variables
    /** The GPU image. The texture owns and destroys it */
    struct SDL_Texture* SdlTexture = nullptr;

    /** Width and height, in pixels */
    FVector2 Size;
};

// A reference to a texture holds a Texture asset
template <>
struct TAssetTypeName<MTexture>
{
    static constexpr FStringView Name = "Texture";
};
