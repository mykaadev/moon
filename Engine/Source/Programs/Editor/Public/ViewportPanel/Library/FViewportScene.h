#pragma once

#include "CoreMinimal.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "World/Data/FRenderFrame.h"

// The 3D side of the editor's view: how the view sees and lights a world's meshes, which mesh a
// line of sight meets (against each mesh's box, then its triangles), the wireframe, the box
// around the selection, and the badges of lights and cameras with the selected camera's frustum.
// Positions on the picture are in its pixels unless they say UI pixels
//
//     const FSceneView View = FViewportScene::MakeSceneView(World, Data.View, Data.PictureSize, EViewMode::Lit);
//     const FMeshHit Hit = FViewportScene::PickMesh(Data, Editor, MousePixel);
//     const FVector Place = FViewportScene::FindPlacePoint(Data, Editor, MousePixel);
class FViewportScene final
{
public: // Functions
    FViewportScene() = delete;

    /** True when World has a mesh component */
    [[nodiscard]] static bool HasMeshes(MWorld& World);

    /** How the view sees World's meshes in a picture PictureSize pixels large, and lights them: the scene's lights and its camera's exposure, or a sun, a sky and automatic exposure when it has none, so a new scene is never black. Unlit shows the base colors under an even light */
    [[nodiscard]] static FSceneView MakeSceneView(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, EViewMode Mode);

    /** The meshes of World to draw, at their places now. bEditWorld leaves out what the editor hides, and darkens what is off */
    [[nodiscard]] static TArray<FRenderMesh> GatherMeshes(class MEditor& Editor, MWorld& World, bool bEditWorld);

    /** The edges of the triangles of Meshes, as lines on the current pane's picture; a mesh with many triangles shows its box */
    [[nodiscard]] static TArray<FGridLine> GetWireframe(FViewportData& Data, class MEditor& Editor, TArrayView<const FRenderMesh> Meshes, FColor Color);

    /** The nearest visible mesh entity of the shown world that the line of sight through Pixel meets; an invalid entity when none */
    [[nodiscard]] static FMeshHit PickMesh(FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /** The nearest visible mesh of the shown world that Ray meets, leaving out the entities Ignored and everything under them; unset when it meets none */
    [[nodiscard]] static TOptional<FMeshHit> TraceMeshes(FViewportData& Data, class MEditor& Editor, const FViewRay& Ray, TArrayView<const MEntity> Ignored);

    /** Where something placed at Pixel lands: on the mesh under it, else on the ground, else on the plane through the view's target */
    [[nodiscard]] static FVector FindPlacePoint(FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /** The light or camera badge under Pixel in the perspective view, the nearest; an invalid entity when none */
    [[nodiscard]] static MEntity PickBadge(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /** The box around Entities: their meshes and sprites and those of everything under them, else a meter around their places. False when none has a place. bOutLoading as GetEntityBounds gives it */
    [[nodiscard]] static bool GetBounds(class MEditor& Editor, TArrayView<const MEntity> Entities, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** The box in the world around the loaded meshes and the sprites of Entity and everything under it; false when none has one. A mesh not loaded yet is asked for, and bOutLoading is true while one is still on its way */
    [[nodiscard]] static bool GetEntityBounds(class MEditor& Editor, MEntity Entity, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** The box around World's entities with meshes; a mesh not loaded yet counts as a meter around its place. False when there is none */
    [[nodiscard]] static bool GetMeshBounds(class MEditor& Editor, MWorld& World, FVector& OutMin, FVector& OutMax);

    /** Adds to Lines what the selection shows in the current pane: a camera's frustum, a sun's direction and a mesh's box, in UI pixels */
    static void AddSelectionLines(TArray<FOverlayLine>& Lines, const FViewportData& Data, class MEditor& Editor, FColor Accent);

    /** Where a line of sight meets the box from Min to Max, at OutDistance along it; false when it misses it or starts inside it. Direction needs no length of 1 */
    [[nodiscard]] static bool IntersectBox(const FViewRay& Ray, const FVector& Min, const FVector& Max, float& OutDistance);

    /** Where a line of sight meets the triangle A, B, C from either side, at OutDistance along it; false when it misses it */
    [[nodiscard]] static bool IntersectTriangle(const FViewRay& Ray, const FVector& A, const FVector& B, const FVector& C, float& OutDistance);

    /** How far along Ray it meets a mesh placed at Transform: its box from BoundsMin to BoundsMax, then its triangles when Triangles has them; unset when it misses */
    [[nodiscard]] static TOptional<float> IntersectMesh(const FViewRay& Ray, const FTransform& Transform, const FVector& BoundsMin, const FVector& BoundsMax, const struct FPickMesh* Triangles);

    /** The box in the world around the box from Min to Max placed at Transform */
    static void TransformBox(const FTransform& Transform, const FVector& Min, const FVector& Max, FVector& OutMin, FVector& OutMax);

    /** The line from From to To on the picture, the part behind the eye cut off; false when all of it is behind */
    [[nodiscard]] static bool ProjectLine(const FCameraView& Camera, FVector2 PictureSize, const FVector& From, const FVector& To, FVector2& OutFrom, FVector2& OutTo);

private:
    /** The triangles of the mesh asset Id, read once while its loaded mesh stays the same; null while the mesh is not loaded */
    [[nodiscard]] static const struct FPickMesh* FindPickMesh(FViewportData& Data, class MEditor& Editor, FAssetId Id);

    /** Adds the twelve edges of the box from Min to Max placed at Transform to Lines, in UI pixels */
    static void AddBox(TArray<FOverlayLine>& Lines, const FViewportData& Data, const FTransform& Transform, const FVector& Min, const FVector& Max, FColor Color);

    /** Adds the line from From to To to Lines, in UI pixels, the part behind the eye cut off */
    static void AddLine(TArray<FOverlayLine>& Lines, const FViewportData& Data, const FVector& From, const FVector& To, FColor Color, float Width);
};
