#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Math/FDoubleVector.h"
#include "Rendering/MMeshTracker.h"

// Draws a world's render frame. The sprites, lights and shapes come from the frame the game built
// (FRenderFrames::Build); the meshes are kept on the renderer from frame to frame, and only what
// changed in the world since the last frame is sent. It keeps the textures the frames name
class MWorldRenderer final
{
public: // Functions
    /** A renderer that loads textures from Assets and keeps its meshes on Renderer */
    MWorldRenderer(class MRenderAssets& InAssets, class MRenderer& InRenderer);

    /** Releases the textures and the renderer's copy of the meshes */
    ~MWorldRenderer();

    MWorldRenderer(const MWorldRenderer&) = delete;
    MWorldRenderer& operator=(const MWorldRenderer&) = delete;

    /** Points the renderer's camera at Frame's camera; leaves it alone when Frame has none */
    void ApplyCamera(const struct FRenderFrame& Frame);

    /**
     * Draws World's meshes and Overlay's, when it is set, as they changed since the last call, lit by Frame's lights
     * and the lamps inside the meshes, as a 3D scene under the sprites, when Frame has a scene. with the boxes around
     * mesh parts while Frame shows them. Warns once each time a frame starts to have several suns, or several sky
     * lights, and once for each part name a mesh does not have
     */
    void DrawMeshes(class MWorld& World, const struct FRenderFrame& Frame, class MWorld* Overlay = nullptr);

    /**
     * Rules for tools: leaves out the entities IsHidden accepts, when it is set; with bDimInactive, inactive entities
     * draw darkly without light rather than not at all. Every mesh is sent again at the next draw
     */
    void SetEditRules(TFunction<bool(MEntity)> IsHidden, bool bDimInactive);

    /** Draws Frame's sprites, in order */
    void DrawSprites(const struct FRenderFrame& Frame);

    /** Draws Frame's debug shapes, over the sprites */
    void DrawDebug(const struct FRenderFrame& Frame);

    /**
     * Draws Shape with Renderer, on Plane: with a 3D scene, a line, circle or box as 3D lines on the plane, over the
     * scene; texts are drawn by DrawDebugTexts
     */
    static void DrawShape(class MRenderer& Renderer, const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /**
     * A line, circle or box shape as the ends of its 3D segments on Plane, two points per segment, at the depth of its
     * center; a circle has 32 segments. Empty for other kinds
     */
    [[nodiscard]] static TArray<FVector> GetPlaneSegments(
        const struct FScenePlane& Plane, const struct FDebugShape& Shape);

    /**
     * Draws the texts among Shapes with Painter, centered where View, in the painter's points, shows them; none behind
     * the view, nor without a view
     */
    static void DrawDebugTexts(TArrayView<const struct FDebugShape> Shapes, const TOptional<struct FCameraView>& View,
        const class SUIPainter& Painter, struct FUIFont Font);

    /**
     * The texture Id when it is loaded; else it asks the render assets to load it on a worker, and returns null until
     * it is. Tools that draw sprites their own way, such as the editor's viewport, find the textures here
     */
    [[nodiscard]] const class MTexture* FindTexture(FAssetId Id);

private: // Functions
    /** Warns with Message when bNow is true and bBefore was not, then keeps bNow in bBefore */
    static void WarnOnRise(bool bNow, bool& bBefore, const char* Message);

    /**
     * Fills Mesh's slot in the renderer when its mesh is loaded; else asks for it, empties the slot and keeps Mesh to
     * try again
     */
    void SendMesh(const FRenderMesh& Mesh);

    /**
     * Draws the boxes around the parts that World's entities draw, and around those that no entity under their body
     * draws, where they rest
     */
    void DrawPartBoxes(class MWorld& World);

    /**
     * Brings the kept instances up to World's changes, seen at Alpha between steps with Overlay's entities over them,
     * and sends the meshes that finished loading
     */
    void UpdateInstances(class MWorld& World, float Alpha, class MWorld* Overlay);

    /** Draws Frame's lights and those of the meshes that carry lights, and their ranges when Frame shows them */
    void DrawLights(const struct FRenderFrame& Frame);

    /** The keys of the parts of Mesh that the entities under Body draw */
    [[nodiscard]] static TSet<uint64> GetDrawnParts(MEntity Body, FAssetId Mesh);

    /** Draws the edges of the box from Min to Max, moved by World, over the scene */
    void DrawBox(const FTransform& World, const FVector& Min, const FVector& Max, FColor Color);

private: // Variables
    /** Loads the textures */
    class MRenderAssets& Assets;

    /** Finds what changed among the world's meshes */
    MMeshTracker Tracker;

    /** The renderer that keeps the meshes */
    class MRenderer& Renderer;

    /** The renderer's number for the kept meshes */
    int32 InstanceScene = IndexNone;

    /** By slot: the meshes whose asset is still loading, sent once it is loaded */
    TMap<int32, FRenderMesh> Pending;

    /** By slot: the meshes that have lamps inside, whose lights are added each frame */
    TMap<int32, FRenderMesh> Lit;

    /** How many loaded meshes the asset manager had replaced at the last draw */
    uint32 MeshReloads = 0;

    /** The world's origin at the last draw; the renderer keeps places relative to it */
    FDoubleVector Origin;

    /** True when the last frame drawn had several suns */
    bool bSeveralSuns = false;

    /** True when the last frame drawn had several sky lights */
    bool bSeveralSkies = false;

    /** Each mesh and part name already warned about as missing, hashed together */
    TSet<uint64> MissingParts;
};
