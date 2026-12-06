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

    /** Draws Frame's meshes, lit by its lights and the lamps inside the meshes, as a 3D scene under the sprites, when Frame has a scene or meshes. Warns once each time a frame starts to have several suns, or several sky lights */
    void DrawMeshes(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Frame's sprites, in order */
    void DrawSprites(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Frame's debug shapes, over the sprites */
    void DrawDebug(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Shape with Renderer, on Plane: with a 3D scene, a line, circle or box as 3D lines on the plane, over the scene; texts are drawn by DrawDebugTexts */
    static void DrawShape(class MRenderer& Renderer, const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /** A line, circle or box shape as the ends of its 3D segments on Plane, two points per segment, at the depth of its center; a circle has 32 segments. Empty for other kinds */
    [[nodiscard]] static TArray<FVector> GetPlaneSegments(const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /** Draws the texts among Shapes with Painter, centered where View, in the painter's points, shows them; none behind the view, nor without a view */
    static void DrawDebugTexts(TArrayView<const struct FDebugShape> Shapes, const TOptional<struct FCameraView>& View, const class SUIPainter& Painter, struct FUIFont Font);

    /** The texture Id when it is loaded; else it asks the asset manager to load it on a worker, and returns null until it is. Tools that draw sprites their own way, such as the editor's viewport, find the textures here */
    [[nodiscard]] const class MTexture* FindTexture(FAssetId Id);

private: // Functions
    /** Warns with Message when bNow is true and bBefore was not, then keeps bNow in bBefore */
    static void WarnOnRise(bool bNow, bool& bBefore, const char* Message);

private: // Variables
    /** Loads the textures */
    class MAssetManager& Assets;

    /** True when the last frame drawn had several suns */
    bool bSeveralSuns = false;

    /** True when the last frame drawn had several sky lights */
    bool bSeveralSkies = false;
};
