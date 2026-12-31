#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Containers/Types/TDenseMap.h"
#include "Core/Math/Types/FDoubleVector.h"
#include "Rendering/Objects/MMeshTracker.h"

// Draws a world's render frame, sending only what changed since the last one
class MWorldRenderer final
{
public: // Functions
    /** A renderer that loads textures from Assets and reads mesh data from Loader */
    MWorldRenderer(class SRenderAssetsSubsystem& InAssets, class MAssetLoader& InLoader, class MRenderer& InRenderer);

    /** Releases the textures and the renderer's copy of the meshes */
    ~MWorldRenderer();

    MWorldRenderer(const MWorldRenderer&) = delete;
    MWorldRenderer& operator=(const MWorldRenderer&) = delete;

    /** Points the renderer's camera at Frame's camera; leaves it alone when Frame has none */
    void ApplyCamera(const struct FRenderFrame& Frame);

    /** Draws World's and Overlay's meshes as a 3D scene under the sprites */
    void DrawMeshes(class MWorld& World, const struct FRenderFrame& Frame, class MWorld* Overlay = nullptr);

    /** Rules for tools: leaves out entities IsHidden accepts; bDimInactive draws them dark */
    void SetEditRules(TFunction<bool(FEntity)> IsHidden, bool bDimInactive);

    /** Lights the lit sprites that are drawn next into the same target with the lights of Frame's 2D scene, and the shadows of what is solid in
     * World, as Camera sees them. False, and nothing, for a scene whose sprites show as they are */
    bool LightSprites(class MWorld& World, const struct FRenderFrame& Frame, const struct FCameraView& Camera);

    /** Draws Frame's sprites, in order, with its tiles, its water and the particles of a 2D scene among them */
    void DrawSprites(const struct FRenderFrame& Frame);

    /** The same with Sprites in place of those of Frame, as the renderer's camera sees them */
    void DrawFlat(const struct FRenderFrame& Frame, const struct FFlatSprites& Sprites);

    /** Draws Frame's debug shapes, over the sprites */
    void DrawDebug(const struct FRenderFrame& Frame);

    /** The texture Id when loaded; else asks for it to load and returns null */
    [[nodiscard]] const class ATextureAsset* FindTexture(FAssetId Id);

    /** How a sprite or tiles with Texture look that are bLit and behind Fog, with the bumps of its normal map once that has loaded */
    [[nodiscard]] struct FFlatLook MakeLook(const class ATextureAsset& Texture, bool bLit, float Fog);

private: // Functions
    /** Draws Tiles as Camera sees them, once their texture is loaded */
    void DrawTiles(const struct FRenderTiles& Tiles, const struct FCameraView& Camera);

    /** Leaves in Particles those that Frame shows in its 3D scene, with their textures */
    void TakeParticles(const struct FRenderFrame& Frame, TArray<struct FRenderParticles>& Particles);

    /** Draws Sprites, in order */
    void DrawSpriteRun(TArrayView<const struct FRenderSprite> Sprites);

    /** Draws the particles of one emitter on Plane, over what is drawn already */
    void DrawFlatParticles(const struct FRenderParticles& Particles, const struct FScenePlane& Plane);

    /** The soft round dot that particles without a texture show in a 2D scene */
    [[nodiscard]] const class ATextureAsset* FindDot();

    /** Warns with Message when bNow is true and bBefore was not, then keeps bNow in bBefore */
    static void WarnOnRise(bool bNow, bool& bBefore, FStringView Message);

    /** Fills Mesh's slot when its mesh is loaded; else asks for it and keeps Mesh */
    void SendMesh(const FRenderMesh& Mesh);

    /** Draws the boxes around the parts that World's entities draw, and unclaimed ones */
    void DrawPartBoxes(class MWorld& World);

    /** Brings the kept instances up to World's changes at Frame's time and sends loaded meshes */
    void UpdateInstances(class MWorld& World, const struct FRenderFrame& Frame, class MWorld* Overlay);

    /** Sends the particles of Frame that are meshes, and takes away those that are gone */
    void SendMeshParticles(const struct FRenderFrame& Frame);

    /** Draws Frame's lights and those of meshes that carry lights */
    void DrawLights(const struct FRenderFrame& Frame);

    /** The keys of the parts of Mesh that the entities under Body draw */
    [[nodiscard]] static TSet<uint64> GetDrawnParts(FEntity Body, FAssetId Mesh);

    /** Draws the edges of the box from Min to Max, moved by World, over the scene */
    void DrawBox(const FTransform& World, const FVector& Min, const FVector& Max, FColor Color);

private: // Variables
    /** Loads the textures */
    class SRenderAssetsSubsystem& Assets;

    /** Where it reads mesh data */
    class MAssetLoader& Loader;

    /** The exposure value of the 2D scene in each target, which follows its light; null for the window */
    TMap<const class ATextureAsset*, float> FlatExposures;

    /** Finds what changed among the world's meshes */
    MMeshTracker Tracker;

    /** The renderer that keeps the meshes */
    class MRenderer& Renderer;

    /** What FindDot gives, once something needs it */
    TUniquePtr<class ATextureAsset> Dot;

    /** The renderer's number for the kept meshes */
    int32 InstanceScene = IndexNone;

    /** The meshes that changed since the last draw, which keeps its memory from frame to frame */
    TArray<FRenderMesh> Sets;

    /** By slot: the meshes whose asset is still loading, sent once it is loaded */
    TDenseMap<int32, FRenderMesh> Pending;

    /** By slot: the meshes that have lamps inside, whose lights are added each frame */
    TDenseMap<int32, FRenderMesh> Lit;

    /** How many loaded meshes and materials the asset manager had replaced at the last draw */
    uint32 Reloads = 0;

    /** The world's origin at the last draw; the renderer keeps places relative to it */
    FDoubleVector Origin;

    /** True when the last frame drawn had several suns */
    bool bSeveralSuns = false;

    /** True when the last frame drawn had several sky lights */
    bool bSeveralSkies = false;

    /** Each mesh and part name already warned about as missing, hashed together */
    TSet<uint64> MissingParts;
};
