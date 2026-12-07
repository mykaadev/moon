#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"

// A run of sprites in a frame that share a texture, which the renderer draws in one call
struct FSpriteBatch final
{
    /** The texture they share */
    FAssetId Texture{};

    /** The first sprite of the run, and how many there are */
    int32 First = 0;
    int32 Count = 0;
};

// Sprite batching: the frame's sorted sprites cut into runs of one texture, and each sprite as
// two textured triangles in screen pixels, with its rotation, tint and region in its corners
class FSpriteBatches final
{
public: // Functions
    FSpriteBatches() = delete;

    /** The runs of Sprites that share a texture, in drawing order */
    [[nodiscard]] static TArray<FSpriteBatch> MakeBatches(TArrayView<const FRenderSprite> Sprites);

    /**
     * Adds Sprite's four corners to Vertices and its two triangles to Indices, as Camera shows it on a screen of
     * OutputSize pixels; TextureSize turns its region into texture coordinates
     */
    static void AddQuad(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite,
        const FCameraView& Camera, FVector2 OutputSize, FVector2 TextureSize);
};
