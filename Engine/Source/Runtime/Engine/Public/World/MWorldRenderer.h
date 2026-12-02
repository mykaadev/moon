#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// Draws a world's render frame with the 2D renderer, seen from above. It never reads a world:
// the game builds an FRenderFrame (FRenderFrames::Build), and this draws it, so drawing can move
// to a thread of its own. It keeps the textures the frames name
class MWorldRenderer final
{
public: // Functions
    /** A renderer that loads textures from Assets */
    explicit MWorldRenderer(class MAssetManager& InAssets);

    /** Releases the textures */
    ~MWorldRenderer();

    MWorldRenderer(const MWorldRenderer&) = delete;
    MWorldRenderer& operator=(const MWorldRenderer&) = delete;

    /** Points the renderer's camera at Frame's camera; leaves it alone when Frame has none */
    void ApplyCamera(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Frame's sprites, in order */
    void DrawSprites(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Frame's debug shapes, over the sprites */
    void DrawDebug(const struct FRenderFrame& Frame, class MRenderer& Renderer);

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
