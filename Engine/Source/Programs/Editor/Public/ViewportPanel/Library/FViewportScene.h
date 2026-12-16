#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"
#include "ViewportPanel/Data/FViewportData.h"

// The 3D side of the editor's view: how the view sees and lights a world's meshes, which mesh a
// line of sight meets (against each mesh's box, then its triangles), the box around the
// selection, and the badges of lights and cameras with the selected camera's frustum, as lines and
// markers in the world. Positions on the picture are in its pixels unless they say UI pixels
//
//     FRenderFrame Frame = FViewportScene::MakeFrame(World, Data.GetPane().View, Data.GetPane().PictureSize, MRenderViews::Lit);
//     const FMeshHit Hit = FViewportScene::PickMesh(Data, Editor, MousePixel, true);
//     const FVector Place = FViewportScene::FindPlacePoint(Data, Editor, World, MousePixel);
class FViewportScene final
{
public: // Functions
    FViewportScene() = delete;

    /** True when World has a mesh component */
    [[nodiscard]] static bool HasMeshes(MWorld& World);

    /**
     * A frame, meshes still to add, of World seen by View in Mode: the scene's sun, sky and camera exposure, or
     * defaults so a new scene is never black
     */
    [[nodiscard]] static FRenderFrame MakeFrame(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, const struct FRenderViewDesc& Mode);

    /** Lights Scene with the editor's own sun and even sky, as it does a world without a light, and draws no sky behind it */
    static void SetDefaultLight(FSceneView& Scene);

    /**
     * The nearest visible mesh entity of the shown world that the line of sight through Pixel meets; an invalid entity
     * when none. bWait reads triangles not yet loaded from disk; without it a mesh's box stands for them until they arrive
     */
    [[nodiscard]] static FMeshHit PickMesh(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel, bool bWait);

    /**
     * The nearest visible mesh of World that Ray meets, leaving out the entities Ignored and everything under them;
     * unset when it meets none. In the shown world, what the editor hides is left out too. bWait reads triangles not yet
     * loaded from disk; without it a mesh's box stands for them until they arrive
     */
    [[nodiscard]] static TOptional<FMeshHit> TraceMeshes(
        class MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const MEntity> Ignored, bool bWait);

    /**
     * Where something placed at Pixel in World lands: on the mesh under it, else on the ground, else on the plane
     * through the view's target
     */
    [[nodiscard]] static FVector FindPlacePoint(const FViewportData& Data, class MEditor& Editor, MWorld& World, FVector2 Pixel);

    /**
     * The picture of the badge that marks Entity: its light's, the first it has of sun, sky, point and spot, else its
     * camera's; unset for neither
     */
    [[nodiscard]] static TOptional<EBadgePicture> GetBadge(MEntity Entity);

    /** True when Entity shows nothing of its own in the scene, no mesh, sprite or badge, so a dot marks it */
    [[nodiscard]] static bool NeedsDot(MEntity Entity);

    /** The light or camera badge under Pixel in the perspective view, the nearest; an invalid entity when none */
    [[nodiscard]] static MEntity PickBadge(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /**
     * The box around Entities: their meshes and sprites and those of everything under them, else a meter around their
     * places. False when none has a place. bOutLoading as GetEntityBounds gives it
     */
    [[nodiscard]] static bool GetBounds(
        class MEditor& Editor, TArrayView<const MEntity> Entities, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /**
     * The box in the world around the loaded meshes and the sprites of Entity and everything under it; false when none
     * has one. A mesh not loaded yet is asked for, and bOutLoading is true while one is still on its way
     */
    [[nodiscard]] static bool GetEntityBounds(class MEditor& Editor, MEntity Entity, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** The box around World's entities with meshes; a mesh not loaded yet counts as a meter around its place. False when there is none */
    [[nodiscard]] static bool GetMeshBounds(class MEditor& Editor, MWorld& World, FVector& OutMin, FVector& OutMax);

    /**
     * Adds to Lines what the shown selection draws in the current pane: a camera's frustum and a sun's direction in
     * Accent, and with Bounds shown a mesh's box in BoundsColor
     */
    static void AddSelectionLines(
        TArray<FDebugShape>& Lines, const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor BoundsColor);

    /**
     * Adds to Lines what Entities draw when selected, again faintly on top in perspective; with Bounds shown, each
     * mesh's box in BoundsColor, or past 256 entities one box around them all. FindMeshBounds gives an entity's own
     * mesh box
     */
    static void AddEntityLines(TArray<FDebugShape>& Lines, const FViewportData& Data,
        TArrayView<const MEntity> Entities, FColor Accent, FColor BoundsColor,
        const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds);

    /**
     * What the renderer outlines in the current pane: the shown selection and everything under it, and the entity a
     * click in this pane would select, faintly, with everything under it, unless it is terrain or more than 256
     * entities. Empty while the game's camera shows the world
     */
    [[nodiscard]] static FRenderOutline MakeOutline(const FViewportData& Data, class MEditor& Editor, FColor Accent);

    /**
     * How far along Ray it meets a mesh placed at Transform: its box from BoundsMin to BoundsMax, then the triangles of
     * Triangles when it is given; unset when it misses
     */
    [[nodiscard]] static TOptional<float> IntersectMesh(const FViewRay& Ray, const FTransform& Transform,
        const FVector& BoundsMin, const FVector& BoundsMax, const FMeshData* Triangles);

    /** Color as the main selection shows through what hides it in perspective: faint */
    [[nodiscard]] static FColor GetSeeThrough(FColor Color);

private:
    /** A mesh whose box a line of sight meets, kept to test its triangles */
    struct FMeshCandidate final
    {
        /** The entity, its mesh asset, where it is and its box in its own space */
        MEntity Entity;
        FAssetId Mesh;
        FTransform Transform;
        FVector BoundsMin;
        FVector BoundsMax;

        /** True when it draws one part of its mesh, whose triangles the mesh's tree of boxes does not hold */
        bool bPart = false;

        /** How far along the line it meets the box */
        float BoxDistance = 0.0f;
    };

    /**
     * The visible meshes of World whose boxes Ray meets, leaving out Ignored and everything under them, and in the
     * shown world what the editor hides
     */
    [[nodiscard]] static TArray<FMeshCandidate> GatherMeshCandidates(
        class MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const MEntity> Ignored);

    /** True when Entity is one of Roots or under one of them */
    [[nodiscard]] static bool IsUnderAny(MEntity Entity, TArrayView<const MEntity> Roots);

    /**
     * The box, in its own space, of what an entity that shows Component draws of Mesh: the body, or the part it names.
     * False for a part the mesh lacks
     */
    [[nodiscard]] static bool GetMeshBox(
        const class MStaticMesh& Mesh, const struct FStaticMeshComponent& Component, FVector& OutMin, FVector& OutMax);

    /** The box, in its own space, of what Entity's loaded mesh draws; false with no mesh, one not loaded yet or a part the mesh lacks */
    [[nodiscard]] static bool FindMeshBox(class MRenderAssets& Assets, MEntity Entity, FVector& OutMin, FVector& OutMax);

    /** The CPU triangles of mesh Id, or null while not loaded; bWait reads them now instead of asking the loader */
    [[nodiscard]] static TSharedPtr<const FMeshData> GetPickData(class MEditor& Editor, FAssetId Id, bool bWait);

    /** Adds the numbers of Entity and of everything under it to Numbers; false when Numbers would pass Limit */
    static bool AddOutlined(TArray<uint32>& Numbers, MEntity Entity, int32 Limit);

    /** True when an entity above Entity is selected */
    [[nodiscard]] static bool HasSelectedParent(const class MEditor& Editor, MEntity Entity);

    /** Adds to Lines one box around all of Entities: their mesh boxes, else a meter around their places, in the look of Style */
    static void AddSelectionBox(TArray<FDebugShape>& Lines, TArrayView<const MEntity> Entities,
        const FDebugShape& Style,
        const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds);

    /**
     * Adds to Lines the frustum of the perspective camera Lens placed at World, its far frame a fixed size on the
     * picture; Density is the thin lines' width
     */
    static void AddFrustum(TArray<FDebugShape>& Lines, const FTransform& World, const struct FCameraComponent& Lens,
        float WorldPerPixel, float Density, const FDebugShape& Style);

    /** Adds to Lines an arrow from World the way a sun placed there shines */
    static void AddSunArrow(TArray<FDebugShape>& Lines, const FTransform& World, float WorldPerPixel, const FDebugShape& Style);

    /** Adds to Lines a line from From to To, Thickness pixels wide, in the look of Style */
    static void AddLine(TArray<FDebugShape>& Lines, const FDebugShape& Style, const FVector& From, const FVector& To, float Thickness);

    /**
     * Adds the twelve edges of the box from Min to Max placed at Transform to Lines, Thickness pixels wide, on top of
     * the scene when bOnTop
     */
    static void AddBox(TArray<FDebugShape>& Lines, const FTransform& Transform, const FVector& Min, const FVector& Max,
        FColor Color, float Thickness, bool bOnTop);
};
