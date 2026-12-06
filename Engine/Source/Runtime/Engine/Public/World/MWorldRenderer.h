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

    /** Draws Frame's meshes, lit by its lights, as a 3D scene under the sprites, when Frame has a scene or meshes, with the boxes around mesh parts while Frame shows them. Warns once each time a frame starts to have several suns, and once for each part name a mesh does not have */
    void DrawMeshes(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Frame's sprites, in order */
    void DrawSprites(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Frame's debug shapes, over the sprites */
    void DrawDebug(const struct FRenderFrame& Frame, class MRenderer& Renderer);

    /** Draws Shape with Renderer, on Plane; texts are drawn by DrawDebugTexts */
    static void DrawShape(class MRenderer& Renderer, const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /** Draws the texts among Shapes with Painter, centered where View, in the painter's points, shows them; none behind the view, nor without a view */
    static void DrawDebugTexts(TArrayView<const struct FDebugShape> Shapes, const TOptional<struct FCameraView>& View, const class SUIPainter& Painter, struct FUIFont Font);

    /** Adds the debug categories of mesh parts and of textures, which the console's show switches, to Debug */
    static void AddCategories(class MDebugDraw& Debug);

    /** The texture Id when it is loaded; else it asks the asset manager to load it on a worker, and returns null until it is. Tools that draw sprites their own way, such as the editor's viewport, find the textures here */
    [[nodiscard]] const class MTexture* FindTexture(FAssetId Id);

public: // Variables
    /** The debug category of the boxes around mesh parts: each part an entity draws in a color of its own, a name its mesh lacks in red, and a part no entity draws in orange where it rests */
    static constexpr FStringView PartsCategory = "parts";

    /** The debug category of the list of textures in GPU memory, with each one's format, size and megabytes */
    static constexpr FStringView TexturesCategory = "textures";

private:
    /** Draws the edges of the box from Min to Max, moved by World, over the scene */
    static void DrawBox(class MRenderer& Renderer, const struct FMatrix44& World, const FVector& Min, const FVector& Max, FColor Color);

    /** Draws the boxes of the parts that Frame's entities draw, and of those that none draws, where their bodies rest */
    void DrawPartBoxes(const struct FRenderFrame& Frame, class MRenderer& Renderer);

private: // Variables
    /** Loads the textures */
    class MAssetManager& Assets;

    /** True when the last frame drawn had several suns */
    bool bSeveralSuns = false;

    /** Each mesh and part name already warned about as missing, hashed together */
    TArray<uint64> MissingParts;
};
