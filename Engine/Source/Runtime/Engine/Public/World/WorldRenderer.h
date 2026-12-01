#pragma once

#include "AssetId.h"
#include "CoreMinimal.h"

// Draws a world with the 2D renderer, seen from above, as FTopDownPlane maps it. The
// application draws the game's world with it each frame; nothing in it changes the world
//
// Owner of:   the textures the world's sprites use, while they are in use
// Writes:     ApplyCamera, DrawSprites, DrawDebug
// Reads:      nothing
// Events:     none
// Uses:       the world, the renderer, the asset manager
// Saved:      nothing
class MWorldRenderer final
{
public: // Functions
    /** A renderer that loads textures from Assets */
    explicit MWorldRenderer(class MAssetManager& InAssets);

    /** Releases the textures */
    ~MWorldRenderer();

    MWorldRenderer(const MWorldRenderer&) = delete;
    MWorldRenderer& operator=(const MWorldRenderer&) = delete;

    /** Points the renderer's camera at the world's active camera, blended Alpha of the way from the last step to this one. Leaves the camera alone when the world has none */
    void ApplyCamera(class MWorld& World, class MRenderer& Renderer, float Alpha);

    /** Draws the visible sprites, lowest draw order first, blended Alpha of the way from the last step to this one */
    void DrawSprites(class MWorld& World, class MRenderer& Renderer, float Alpha);

    /** Draws the debug shapes of Debug and the colliders whose categories it shows, over the world, blended Alpha of the way from the last step to this one */
    void DrawDebug(class MWorld& World, class MRenderer& Renderer, float Alpha, const class MDebugDraw& Debug);

    /** Draws Shape with Renderer, on the top-down plane */
    static void DrawShape(class MRenderer& Renderer, const struct FDebugShape& Shape);

    /** The texture Id, loaded once; null when it cannot be loaded. Tools that draw sprites their own way, such as the editor's viewport, find the textures here */
    [[nodiscard]] const class MTexture* FindTexture(FAssetId Id);

private: // Variables
    /** Loads the textures */
    class MAssetManager& Assets;

    /** The textures in use, by id; null for one that failed to load */
    TMap<FAssetId, TSharedPtr<class MTexture>> Textures;
};
