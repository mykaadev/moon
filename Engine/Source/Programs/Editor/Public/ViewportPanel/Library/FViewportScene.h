#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/FCameraView.h"
#include "Rendering/RenderingTypes.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "World/Data/FRenderFrame.h"

// The 3D side of the editor's view: how the view sees and lights a world's meshes, which mesh a
// line of sight meets (against each mesh's box, then its triangles), the box around the
// selection, and the badges of lights and cameras with the selected camera's frustum, as lines and
// markers in the world. Positions on the picture are in its pixels unless they say UI pixels
//
//     FRenderFrame Frame = FViewportScene::MakeFrame(World, Data.View, Data.PictureSize, ESceneViewMode::Lit);
//     const FMeshHit Hit = FViewportScene::PickMesh(Data, Editor, MousePixel);
//     const FVector Place = FViewportScene::FindPlacePoint(Data, Editor, World, MousePixel);
class FViewportScene final
{
public: // Functions
    FViewportScene() = delete;

    /** True when World has a mesh component */
    [[nodiscard]] static bool HasMeshes(MWorld& World);

    /** A frame with no meshes yet, of how the view sees World in a picture PictureSize pixels large and lights it: the scene's sun and sky, marked when it has several of either, and its camera's exposure, or a sun, a sky and automatic exposure when it has none, so a new scene is never black. Mode is the view mode it draws; one that draws no light takes no point or spot light */
    [[nodiscard]] static FRenderFrame MakeFrame(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, ESceneViewMode Mode);

    /** The meshes of World to draw, at their places now. bEditWorld leaves out what the editor hides, and darkens what is off */
    [[nodiscard]] static TArray<FRenderMesh> GatherMeshes(class MEditor& Editor, MWorld& World, bool bEditWorld);

    /** The nearest visible mesh entity of the shown world that the line of sight through Pixel meets; an invalid entity when none */
    [[nodiscard]] static FMeshHit PickMesh(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /** The nearest visible mesh of World that Ray meets, leaving out the entities Ignored and everything under them; unset when it meets none. In the shown world, what the editor hides is left out too */
    [[nodiscard]] static TOptional<FMeshHit> TraceMeshes(class MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const MEntity> Ignored);

    /** Where something placed at Pixel in World lands: on the mesh under it, else on the ground, else on the plane through the view's target */
    [[nodiscard]] static FVector FindPlacePoint(const FViewportData& Data, class MEditor& Editor, MWorld& World, FVector2 Pixel);

    /** The picture of the badge that marks Entity: its light's, the first it has of sun, sky, point and spot, else its camera's; unset for neither */
    [[nodiscard]] static TOptional<EBadgePicture> GetBadge(MEntity Entity);

    /** True when Entity shows nothing of its own in the scene, no mesh, sprite or badge, so a dot marks it */
    [[nodiscard]] static bool NeedsDot(MEntity Entity);

    /** The badge of Picture as an image Size pixels square: a dark disc in a light ring with the picture inside, its corners clear */
    [[nodiscard]] static FImage MakeBadgeImage(EBadgePicture Picture, int32 Size);

    /** The light or camera badge under Pixel in the perspective view, the nearest; an invalid entity when none */
    [[nodiscard]] static MEntity PickBadge(const FViewportData& Data, class MEditor& Editor, FVector2 Pixel);

    /** The box around Entities: their meshes and sprites and those of everything under them, else a meter around their places. False when none has a place. bOutLoading as GetEntityBounds gives it */
    [[nodiscard]] static bool GetBounds(class MEditor& Editor, TArrayView<const MEntity> Entities, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** The box in the world around the loaded meshes and the sprites of Entity and everything under it; false when none has one. A mesh not loaded yet is asked for, and bOutLoading is true while one is still on its way */
    [[nodiscard]] static bool GetEntityBounds(class MEditor& Editor, MEntity Entity, FVector& OutMin, FVector& OutMax, bool& bOutLoading);

    /** The box around World's entities with meshes; a mesh not loaded yet counts as a meter around its place. False when there is none */
    [[nodiscard]] static bool GetMeshBounds(class MEditor& Editor, MWorld& World, FVector& OutMin, FVector& OutMax);

    /** Adds to Lines what the shown selection draws in the current pane: a camera's frustum, a sun's direction and a mesh's box */
    static void AddSelectionLines(TArray<FOverlayLine>& Lines, const FViewportData& Data, class MEditor& Editor, FColor Accent);

    /** Adds to Lines what Entities draw when selected, in Accent; FindMeshBounds gives an entity's mesh box in its own space, false for none. In perspective the scene hides them and Primary's lines are drawn again faintly on top; in the flat views they are on top. Past 256 entities, one box around them all is drawn instead */
    static void AddEntityLines(TArray<FOverlayLine>& Lines, const FViewportData& Data, TArrayView<const MEntity> Entities, MEntity Primary, FColor Accent, const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds);

    /** How far along Ray it meets a mesh placed at Transform: its box from BoundsMin to BoundsMax, then the triangles of Triangles when it is given; unset when it misses */
    [[nodiscard]] static TOptional<float> IntersectMesh(const FViewRay& Ray, const FTransform& Transform, const FVector& BoundsMin, const FVector& BoundsMax, const FMeshData* Triangles);

    /** The box in the world around the box from Min to Max placed at Transform */
    static void TransformBox(const FTransform& Transform, const FVector& Min, const FVector& Max, FVector& OutMin, FVector& OutMax);

private:
    /** The CPU data of the mesh asset Id, held only by the caller; null while its GPU mesh is not loaded or it cannot be read. With bWait it is read now when the loader has none, else the loader is asked for it and it is null until the read is done */
    [[nodiscard]] static TSharedPtr<const FMeshData> GetPickData(class MEditor& Editor, FAssetId Id, bool bWait);

    /** Adds the twelve edges of the box from Min to Max placed at Transform to Lines */
    static void AddBox(TArray<FOverlayLine>& Lines, const FTransform& Transform, const FVector& Min, const FVector& Max, FColor Color, EDepthTest Depth);

    /** Paints Color over Image where Distance, from a point in the badge's units to the edge of a shape, is below zero, blending the edge */
    static void PaintBadge(FImage& Image, FColor Color, const TFunction<float(FVector2)>& Distance);
};
