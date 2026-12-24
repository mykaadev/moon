#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FRenderFrame.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"
#include "ViewportPanel/Data/FViewportData.h"

// The 3D side of the editor's view: lighting, mesh picking, selection bounds and badges
class FViewportScene final
{
public: // Functions
    FViewportScene() = delete;

    /** True when World has a mesh component */
    [[nodiscard]] static bool HasMeshes(MWorld& World);

    /** A frame of World seen by View in Mode, with the scene's lighting or defaults */
    [[nodiscard]] static FRenderFrame MakeFrame(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, const struct FRenderViewDesc& Mode);

    /** Lights Scene with the editor's own sun and even sky, and draws no sky behind it */
    static void SetDefaultLight(FSceneView& Scene);

    /** The nearest visible mesh entity the line of sight through Pixel meets */
    [[nodiscard]] static FMeshHit PickMesh(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel, bool bWait);

    /** The nearest visible mesh of World that Ray meets, skipping Ignored; unset when none */
    [[nodiscard]] static TOptional<FMeshHit> TraceMeshes(
        class MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const MEntity> Ignored, bool bWait);

    /** What Ray meets first in the shown world for a tool, water left out: a mesh, or the plane at height 0 */
    [[nodiscard]] static TOptional<struct FToolViewHit> FindToolHit(class MEditor& Editor, const FViewRay& Ray);

    /** Where something placed at Pixel in World lands: on a mesh, else the ground, else the plane */
    [[nodiscard]] static FVector FindPlacePoint(const FViewportData& Data, class MEditor& Editor, MWorld& World, FVector2 Pixel);

    /** The picture of the badge that marks Entity, from its light or camera; unset for neither */
    [[nodiscard]] static TOptional<EBadgePicture> GetBadge(MEntity Entity);

    /** True when Entity shows nothing of its own in the scene, so a dot marks it */
    [[nodiscard]] static bool NeedsDot(MEntity Entity);

    /** The nearest light or camera badge under Pixel in the perspective view */
    [[nodiscard]] static MEntity PickBadge(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /** The box around Entities and what is under them; false when none has a place */
    [[nodiscard]] static bool GetBounds(
        class MEditor& Editor, TArrayView<const MEntity> Entities, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** The box around the loaded meshes and sprites of Entity and its children */
    [[nodiscard]] static bool GetEntityBounds(class MEditor& Editor, MEntity Entity, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** Sprite of Entity as it shows now: while the game is stopped, with what its flipbook or a component of a module puts there */
    [[nodiscard]] static struct FSpriteComponent GetShownSprite(class MEditor& Editor, MEntity Entity, const FSpriteComponent& Sprite);

    /** The box around World's entities with meshes; false when there is none */
    [[nodiscard]] static bool GetMeshBounds(class MEditor& Editor, MWorld& World, FVector& OutMin, FVector& OutMax);

    /** Adds to Lines what the shown selection draws in the current pane */
    static void AddSelectionLines(
        TArray<FDebugShape>& Lines, const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor BoundsColor);

    /** Adds to Lines what selected Entities draw; past 256 entities, one box around them all */
    static void AddEntityLines(TArray<FDebugShape>& Lines, const FViewportData& Data,
        TArrayView<const MEntity> Entities, FColor Accent, FColor BoundsColor,
        const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds);

    /** What the renderer outlines in the current pane */
    [[nodiscard]] static FRenderOutline MakeOutline(const FViewportData& Data, class MEditor& Editor, FColor Accent);

    /** How far along Ray it meets a mesh placed at Transform; unset on a miss */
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

    /** The visible meshes of World whose boxes Ray meets, skipping Ignored and their children */
    [[nodiscard]] static TArray<FMeshCandidate> GatherMeshCandidates(
        class MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const MEntity> Ignored);

    /** True when Entity is one of Roots or under one of them */
    [[nodiscard]] static bool IsUnderAny(MEntity Entity, TArrayView<const MEntity> Roots);

    /** The box, in its own space, of what an entity showing Component draws of Mesh */
    [[nodiscard]] static bool GetMeshBox(
        const class MStaticMesh& Mesh, const struct FStaticMeshComponent& Component, FVector& OutMin, FVector& OutMax);

    /** The box, in its own space, of what Entity's loaded mesh draws */
    [[nodiscard]] static bool FindMeshBox(class MRenderAssets& Assets, MEntity Entity, FVector& OutMin, FVector& OutMax);

    /** The CPU triangles of mesh Id, or null while not loaded */
    [[nodiscard]] static TSharedPtr<const FMeshData> GetPickData(class MEditor& Editor, FAssetId Id, bool bWait);

    /** Adds the numbers of Entity and of everything under it to Numbers */
    static bool AddOutlined(TArray<uint32>& Numbers, MEntity Entity, int32 Limit);

    /** True when an entity above Entity is selected */
    [[nodiscard]] static bool HasSelectedParent(const class MEditor& Editor, MEntity Entity);

    /** Adds to Lines one box around all of Entities in the look of Style */
    static void AddSelectionBox(TArray<FDebugShape>& Lines, TArrayView<const MEntity> Entities,
        const FDebugShape& Style,
        const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds);

    /** Adds to Lines the frustum of the perspective camera Lens placed at World */
    static void AddFrustum(TArray<FDebugShape>& Lines, const FTransform& World, const struct FCameraComponent& Lens,
        float WorldPerPixel, float Density, const FDebugShape& Style);

    /** Adds to Lines an arrow from World the way a sun placed there shines */
    static void AddSunArrow(TArray<FDebugShape>& Lines, const FTransform& World, float WorldPerPixel, const FDebugShape& Style);

    /** Adds to Lines a line from From to To, Thickness pixels wide, in the look of Style */
    static void AddLine(TArray<FDebugShape>& Lines, const FDebugShape& Style, const FVector& From, const FVector& To, float Thickness);

    /** Adds the twelve edges of the box from Min to Max at Transform to Lines */
    static void AddBox(TArray<FDebugShape>& Lines, const FTransform& Transform, const FVector& Min, const FVector& Max,
        FColor Color, float Thickness, bool bOnTop);
};
