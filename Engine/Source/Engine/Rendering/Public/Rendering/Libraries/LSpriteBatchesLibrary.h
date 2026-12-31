#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FCameraView.h"
#include "Rendering/Types/FRenderFrame.h"
#include "Rendering/Types/RenderingTypes.h"

// A run of sprites in a frame that share a texture, their fog and whether they are lit, which the renderer draws in one call
struct FSpriteBatch final
{
    /** The texture they share */
    FAssetId Texture;

    /** True when the lights of the scene light them */
    bool bLit = true;

    /** How thick the fog before them is */
    float Fog = 0.0f;

    /** The first sprite of the run, and how many there are */
    int32 First = 0;
    int32 Count = 0;
};

// Sprite batching: sorted sprites cut into one-texture runs of textured triangles
class LSpriteBatchesLibrary final
{
public: // Functions
    LSpriteBatchesLibrary() = delete;

    /** The runs of Sprites that are drawn alike, in drawing order */
    [[nodiscard]] static TArray<FSpriteBatch> MakeBatches(TArrayView<const FRenderSprite> Sprites);

    /** Adds Sprite's four corners and two triangles, as Camera shows it on OutputSize; nothing for one that lies beside the picture */
    static void AddSprite(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite,
        const FCameraView& Camera, FVector2 OutputSize, FVector2 TextureSize);

    /** Adds the corners and triangles of each of Particles, laid flat on Plane, as Camera shows them on OutputSize */
    static void AddParticles(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderParticles& Particles,
        const FScenePlane& Plane, const FCameraView& Camera, FVector2 OutputSize);

private: // Functions
    /** The same for particles that a band goes along */
    static void AddRibbons(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderParticles& Particles,
        const FScenePlane& Plane, const FCameraView& Camera, FVector2 OutputSize);

    /** Adds a bent Sprite, which shows the texture from Min to Max, each from 0 to 1 */
    static void AddPosed(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite, const FCameraView& Camera, FVector2 OutputSize,
        FVector2 Min, FVector2 Max);
};
