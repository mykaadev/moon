#include "ViewportPanel/Library/FViewportScene.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Assets/MAssetLoader.h"
#include "Meshes/Library/FMeshes.h"
#include "Profiling/MTraceScope.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MStaticMesh.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "World/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <cfloat>
#include <cmath>

// How near the mouse must be to a badge to take it, and how long the selection's lines are, in UI pixels
static constexpr float BadgeReach = 12.0f;
static constexpr float FrustumPixels = 80.0f;
static constexpr float SunArrowPixels = 90.0f;

// How wide a badge's picture is in its own units: a disc 24 across, its ring, and room to blend their edge
static constexpr float BadgeUnits = 28.0f;

// Past this many selected entities, one box around all of them stands for their lines
static constexpr int32 MaxSelectionShapes = 256;

// How strongly the main selection shows through what hides it, in perspective
static constexpr float SeeThroughAlpha = 0.35f;

// The light a scene with no lights of its own gets: a sun at noon from the side, and a clear sky
static constexpr FVector DefaultSunDirection{-0.45f, -0.3f, -0.84f};
static constexpr float DefaultSunLux = 100000.0f;
static constexpr float DefaultSkyNits = 5000.0f;

bool FViewportScene::HasMeshes(MWorld& World)
{
    bool bFound = false;
    World.Each<FStaticMeshComponent>([&bFound](MEntity, const FStaticMeshComponent&)
        { bFound = true; });
    return bFound;
}

FRenderFrame FViewportScene::MakeFrame(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, ESceneViewMode Mode)
{
    FRenderFrame Frame;
    Frame.bScene = true;
    FSceneView& Scene = Frame.Scene;
    Scene.Eye = View.GetPose().GetEye();
    Scene.Rotation = View.GetPose().GetRotation();
    Scene.Projection = View.GetPose().IsOrthographic() ? ECameraProjection::Orthographic : ECameraProjection::Perspective;
    Scene.FieldOfView = View.GetFieldOfView();
    Scene.ViewSize = FMath::Max(FMath::Min(PictureSize.X, PictureSize.Y), 1.0f) / FMath::Max(View.GetPose().PixelsPerCentimeter, 1.0e-6f);
    Scene.NearClip = 2.0f;
    Scene.ViewMode = Mode;

    // A view that draws no light, such as Unlit, needs no point or spot light
    Frame.bLocalLights = FRenderViews::HasSceneLight(Mode);

    // The exposure of the scene's camera, the active one with the highest priority, else automatic
    const FCameraComponent* SceneCamera = nullptr;
    World.Each<FCameraComponent>([&SceneCamera](MEntity, const FCameraComponent& Camera)
        {
        if (Camera.bActive && (SceneCamera == nullptr || Camera.Priority > SceneCamera->Priority))
        {
            SceneCamera = &Camera;
        } });
    if (SceneCamera != nullptr)
    {
        Scene.Exposure = SceneCamera->Exposure;
        Scene.BloomIntensity = SceneCamera->BloomIntensity;
    }
    else
    {
        Scene.Exposure = {.bAutomatic = true, .AdaptationSpeed = 3.0f};
    }

    // The scene's lights, or a sun and a sky, so a new scene is never black
    int32 SunCount = 0;
    int32 SkyCount = 0;
    if (!FRenderFrames::AddLights(World, Scene, SunCount, SkyCount))
    {
        Scene.SunDirection = DefaultSunDirection.GetSafeNormal();
        Scene.SunLight = FLinearColor::FromColor(FColor::FromHex(0xFFF2DF)) * DefaultSunLux;
        Scene.SkyLight = FLinearColor::FromColor(FColor::FromHex(0xBBD4FF)) * DefaultSkyNits;
        Scene.GroundAlbedo = FLinearColor::FromColor(FSkyLightComponent{}.GroundColor);
    }
    Frame.bSeveralSuns = SunCount > 1;
    Frame.bSeveralSkies = SkyCount > 1;
    return Frame;
}

TArray<FRenderMesh> FViewportScene::GatherMeshes(MEditor& Editor, MWorld& World, bool bEditWorld)
{
    TArray<FRenderMesh> Meshes;
    World.Each<FStaticMeshComponent, FTransformComponent>([&Meshes, &Editor, bEditWorld](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
        if (!Mesh.bVisible || !Mesh.Mesh.IsValid() || (bEditWorld && !Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
        {
            return;
        }

        // An entity that is off shows darkly in the editor, so it can still be found, and gives off no light
        FColor Tint = Mesh.Tint;
        float EmissiveScale = Mesh.EmissiveScale;
        if (!Entity.IsActive())
        {
            Tint = {static_cast<uint8>(Tint.R / 3), static_cast<uint8>(Tint.G / 3), static_cast<uint8>(Tint.B / 3), Tint.A};
            EmissiveScale = 0.0f;
        }
        Meshes.Add({.Mesh = Mesh.Mesh, .Transform = Transform.World, .Tint = Tint, .bCastShadows = Mesh.bCastShadows, .EmissiveScale = EmissiveScale, .Cell = Mesh.Cell, .bMoved = Transform.bMoved, .Id = Entity.GetNumber()}); });
    return Meshes;
}

TSharedPtr<const FMeshData> FViewportScene::GetPickData(MEditor& Editor, FAssetId Id, bool bWait)
{
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    if (!Assets.FindMesh(Id).IsValid())
    {
        return nullptr;
    }
    MAssetLoader& Loader = Assets.GetLoader();
    if (TSharedPtr<const FMeshData> Shared = Loader.FindMeshData(Id); Shared.IsValid())
    {
        return Shared;
    }
    if (!bWait)
    {
        Loader.RequestMeshData(Id);
        return nullptr;
    }
    TResult<TSharedPtr<const FMeshData>> Loaded = Loader.LoadMeshData(Id);
    return Loaded.IsError() ? nullptr : Loaded.StealValue();
}

FMeshHit FViewportScene::PickMesh(const FViewportData& Data, MEditor& Editor, FVector2 Pixel)
{
    const TOptional<FMeshHit> Hit = TraceMeshes(Editor, Editor.GetShownWorld(), FViewportGizmo::GetRay(Data.View.GetCameraView(), Data.PictureSize, Pixel), {});
    return Hit.IsSet() ? Hit.GetValue() : FMeshHit();
}

FVector FViewportScene::FindPlacePoint(const FViewportData& Data, MEditor& Editor, MWorld& World, FVector2 Pixel)
{
    if (const TOptional<FMeshHit> Hit = TraceMeshes(Editor, World, FViewportGizmo::GetRay(Data.View.GetCameraView(), Data.PictureSize, Pixel), {}); Hit.IsSet())
    {
        return Hit->Location;
    }
    return Data.View.UnprojectToGround(Pixel, Data.PictureSize);
}

TOptional<FMeshHit> FViewportScene::TraceMeshes(MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const MEntity> Ignored)
{
    ENGINE_TRACE_SCOPE("Editor.TraceMeshes");
    MAssetManager& Assets = Editor.GetApplication().GetAssets();

    // The boxes the line meets, then the triangles of those nearer than the best so far
    struct FCandidate final
    {
        /** The entity, its mesh and where it is */
        MEntity Entity;
        FAssetId Mesh;
        FTransform Transform;
        FVector BoundsMin;
        FVector BoundsMax;

        /** Where the line meets its box */
        float BoxDistance = 0.0f;
    };
    TArray<FCandidate> Candidates;
    const bool bEditWorld = &World == &Editor.GetShownWorld() && !Editor.IsPlaying();
    World.Each<FStaticMeshComponent, FTransformComponent>([&Candidates, &Editor, &Assets, &Ray, Ignored, bEditWorld](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
        if (!Mesh.bVisible || !Mesh.Mesh.IsValid() || (bEditWorld && Editor.IsHiddenInEditor(Entity)))
        {
            return;
        }

        // Not an ignored entity, nor one under it
        for (MEntity Above = Entity; Above.IsValid(); Above = Above.GetParent())
        {
            for (const MEntity Skipped : Ignored)
            {
                if (Above == Skipped)
                {
                    return;
                }
            }
        }
        const TSharedPtr<MStaticMesh> Loaded = Assets.FindMesh(Mesh.Mesh);
        if (!Loaded.IsValid())
        {
            return;
        }
        if (const TOptional<float> Distance = IntersectMesh(Ray, Transform.World, Loaded->GetBoundsMin(), Loaded->GetBoundsMax(), nullptr); Distance.IsSet())
        {
            Candidates.Add({.Entity = Entity, .Mesh = Mesh.Mesh, .Transform = Transform.World, .BoundsMin = Loaded->GetBoundsMin(), .BoundsMax = Loaded->GetBoundsMax(), .BoxDistance = Distance.GetValue()});
        } });
    Candidates.Sort([](const FCandidate& Left, const FCandidate& Right)
        { return Left.BoxDistance < Right.BoxDistance; });
    TOptional<FMeshHit> Best;
    float BestDistance = FLT_MAX;
    for (const FCandidate& Candidate : Candidates)
    {
        if (Candidate.BoxDistance >= BestDistance)
        {
            break;
        }
        if (const TOptional<float> Distance = IntersectMesh(Ray, Candidate.Transform, Candidate.BoundsMin, Candidate.BoundsMax, GetPickData(Editor, Candidate.Mesh, true).Get());
            Distance.IsSet() && Distance.GetValue() < BestDistance)
        {
            BestDistance = Distance.GetValue();
            Best = FMeshHit{.Entity = Candidate.Entity, .Distance = BestDistance, .Location = Ray.Start + Ray.Direction * BestDistance};
        }
    }
    return Best;
}

TOptional<EBadgePicture> FViewportScene::GetBadge(MEntity Entity)
{
    if (Entity.Has<FDirectionalLightComponent>())
    {
        return EBadgePicture::Sun;
    }
    if (Entity.Has<FSkyLightComponent>())
    {
        return EBadgePicture::Sky;
    }
    if (Entity.Has<FPointLightComponent>())
    {
        return EBadgePicture::Point;
    }
    if (Entity.Has<FSpotLightComponent>())
    {
        return EBadgePicture::Spot;
    }
    if (Entity.Has<FCameraComponent>())
    {
        return EBadgePicture::Camera;
    }
    return {};
}

bool FViewportScene::NeedsDot(MEntity Entity)
{
    return !Entity.Has<FStaticMeshComponent>() && !Entity.Has<FSpriteComponent>() && !GetBadge(Entity).IsSet();
}

FImage FViewportScene::MakeBadgeImage(EBadgePicture Picture, int32 Size)
{
    FImage Image{.Width = Size, .Height = Size};
    Image.Pixels.SetNum(Size * Size * 4);

    // Distances to each part, in the badge's own units: the disc is 12 units across from its middle
    const auto Circle = [](FVector2 Center, float Radius)
    {
        return [Center, Radius](FVector2 Point) { return (Point - Center).Length() - Radius; };
    };
    const auto Box = [](FVector2 Min, FVector2 Max)
    {
        return [Min, Max](FVector2 Point)
        {
            const FVector2 Half = (Max - Min) * 0.5f;
            const FVector2 Offset = Point - (Min + Max) * 0.5f;
            const FVector2 Outside{FMath::Abs(Offset.X) - Half.X, FMath::Abs(Offset.Y) - Half.Y};
            return FVector2{FMath::Max(Outside.X, 0.0f), FMath::Max(Outside.Y, 0.0f)}.Length() + FMath::Min(FMath::Max(Outside.X, Outside.Y), 0.0f);
        };
    };
    const auto Segment = [](FVector2 From, FVector2 To, float Width)
    {
        return [From, To, Width](FVector2 Point)
        {
            const FVector2 Along = To - From;
            const float Part = FMath::Clamp(FVector2::DotProduct(Point - From, Along) / FMath::Max(Along.LengthSquared(), 1.0e-6f), 0.0f, 1.0f);
            return (Point - From - Along * Part).Length() - Width * 0.5f;
        };
    };
    const auto Convex = [](TArray<FVector2> Corners)
    {
        return [Corners](FVector2 Point)
        {
            // The farthest the point is outside any edge; the corners may go either way round
            float Area = 0.0f;
            for (int32 Index = 0; Index < Corners.Num(); ++Index)
            {
                const FVector2 A = Corners[Index];
                const FVector2 B = Corners[(Index + 1) % Corners.Num()];
                Area += A.X * B.Y - B.X * A.Y;
            }
            const float Turn = Area >= 0.0f ? 1.0f : -1.0f;
            float Distance = -FLT_MAX;
            for (int32 Index = 0; Index < Corners.Num(); ++Index)
            {
                const FVector2 A = Corners[Index];
                const FVector2 Edge = Corners[(Index + 1) % Corners.Num()] - A;
                const FVector2 Offset = Point - A;
                Distance = FMath::Max(Distance, -Turn * (Edge.X * Offset.Y - Edge.Y * Offset.X) / FMath::Max(Edge.Length(), 1.0e-6f));
            }
            return Distance;
        };
    };

    // A dark disc in a light ring, which the selection's tint colors
    const FColor Light = FColor::FromHex(0xC5CAD3);
    const FColor Warm = FColor::FromHex(0xF2CC8F);
    PaintBadge(Image, FColor::FromHex(0x16181C).WithAlpha(200), Circle({0.0f, 0.0f}, 12.0f));
    PaintBadge(Image, Light, [](FVector2 Point) { return FMath::Abs(Point.Length() - 12.0f) - 0.9f; });
    switch (Picture)
    {
    case EBadgePicture::Sun:
        // A disc with eight rays
        PaintBadge(Image, Warm, Circle({0.0f, 0.0f}, 3.5f));
        for (int32 Ray = 0; Ray < 8; ++Ray)
        {
            const FVector2 Direction = FVector2::FromAngle(FMath::Pi * 0.25f * static_cast<float>(Ray));
            PaintBadge(Image, Warm, Segment(Direction * 5.5f, Direction * 7.5f, 1.5f));
        }
        break;
    case EBadgePicture::Sky:
        // A cloud: three round tops on a flat base
        PaintBadge(Image, Light, Circle({-3.5f, 1.0f}, 3.0f));
        PaintBadge(Image, Light, Circle({0.5f, -1.0f}, 4.0f));
        PaintBadge(Image, Light, Circle({4.0f, 1.5f}, 2.5f));
        PaintBadge(Image, Light, Box({-3.5f, 1.0f}, {4.0f, 4.0f}));
        break;
    case EBadgePicture::Point:
        // A bulb on a small base
        PaintBadge(Image, Warm, Circle({0.0f, -1.5f}, 4.5f));
        PaintBadge(Image, Light, Box({-2.0f, 3.5f}, {2.0f, 6.0f}));
        break;
    case EBadgePicture::Spot:
        // A lamp head with its beam widening below
        PaintBadge(Image, Light, Box({-2.5f, -6.5f}, {2.5f, -3.0f}));
        PaintBadge(Image, Warm, Convex({{-2.5f, -3.0f}, {2.5f, -3.0f}, {6.0f, 6.0f}, {-6.0f, 6.0f}}));
        break;
    case EBadgePicture::Camera:
    {
        // A body with a lens in front
        const auto Body = Box({-6.0f, -3.5f}, {2.0f, 3.5f});
        PaintBadge(Image, Light, [Body](FVector2 Point) { return FMath::Abs(Body(Point)) - 0.75f; });
        PaintBadge(Image, Light, Convex({{2.0f, 0.0f}, {6.5f, -3.0f}, {6.5f, 3.0f}}));
        break;
    }
    }
    return Image;
}

void FViewportScene::PaintBadge(FImage& Image, FColor Color, const TFunction<float(FVector2)>& Distance)
{
    // The image spans 28 units, the disc and its ring with room to blend their edge; a pixel is covered by how far inside it is
    const float UnitsPerPixel = BadgeUnits / static_cast<float>(FMath::Max(Image.Width, 1));
    for (int32 Y = 0; Y < Image.Height; ++Y)
    {
        for (int32 X = 0; X < Image.Width; ++X)
        {
            const FVector2 Point{(static_cast<float>(X) + 0.5f) * UnitsPerPixel - BadgeUnits * 0.5f, (static_cast<float>(Y) + 0.5f) * UnitsPerPixel - BadgeUnits * 0.5f};
            const float Coverage = FMath::Clamp(0.5f - Distance(Point) / UnitsPerPixel, 0.0f, 1.0f);
            if (Coverage <= 0.0f)
            {
                continue;
            }

            // Over what is there, in straight alpha
            uint8* const Pixel = &Image.Pixels[(Y * Image.Width + X) * 4];
            const float Alpha = static_cast<float>(Color.A) / 255.0f * Coverage;
            const float Below = static_cast<float>(Pixel[3]) / 255.0f * (1.0f - Alpha);
            const float Total = Alpha + Below;
            const uint8 Channels[] = {Color.R, Color.G, Color.B};
            for (int32 Channel = 0; Channel < 3; ++Channel)
            {
                const float Mixed = (static_cast<float>(Channels[Channel]) * Alpha + static_cast<float>(Pixel[Channel]) * Below) / FMath::Max(Total, 1.0e-6f);
                Pixel[Channel] = static_cast<uint8>(FMath::Clamp(Mixed + 0.5f, 0.0f, 255.0f));
            }
            Pixel[3] = static_cast<uint8>(FMath::Clamp(Total * 255.0f + 0.5f, 0.0f, 255.0f));
        }
    }
}

MEntity FViewportScene::PickBadge(const FViewportData& Data, MEditor& Editor, FVector2 Pixel)
{
    const FCameraView Camera = Data.View.GetCameraView();
    MEntity Best;
    float BestDistance = BadgeReach * Data.Density;
    Editor.GetShownWorld().Each<FTransformComponent>([&Best, &BestDistance, &Camera, &Data, &Editor, Pixel](MEntity Entity, const FTransformComponent& Transform)
        {
        if (!GetBadge(Entity).IsSet() || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
        {
            return;
        }
        const FCameraPoint Point = Camera.Project(Transform.World.Location, Data.PictureSize);
        const float Distance = (Point.Screen - Pixel).Length();
        if (Point.Depth > 1.0f && Distance <= BestDistance)
        {
            Best = Entity;
            BestDistance = Distance;
        } });
    return Best;
}

bool FViewportScene::GetBounds(MEditor& Editor, TArrayView<const MEntity> Entities, FVector& OutMin, FVector& OutMax, bool& bOutLoading)
{
    OutMin = {FLT_MAX, FLT_MAX, FLT_MAX};
    OutMax = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    bOutLoading = false;
    for (const MEntity Entity : Entities)
    {
        const FTransformComponent* const Transform = Entity.Find<FTransformComponent>();
        if (Transform == nullptr)
        {
            continue;
        }

        // An entity with nothing to show counts as a meter around its place
        FVector Min;
        FVector Max;
        bool bLoading = false;
        const bool bShows = GetEntityBounds(Editor, Entity, Min, Max, bLoading);
        bOutLoading = bOutLoading || bLoading;
        if (!bShows)
        {
            Min = Transform->World.Location - FVector{50.0f, 50.0f, 50.0f};
            Max = Transform->World.Location + FVector{50.0f, 50.0f, 50.0f};
        }
        OutMin = {FMath::Min(OutMin.X, Min.X), FMath::Min(OutMin.Y, Min.Y), FMath::Min(OutMin.Z, Min.Z)};
        OutMax = {FMath::Max(OutMax.X, Max.X), FMath::Max(OutMax.Y, Max.Y), FMath::Max(OutMax.Z, Max.Z)};
    }
    return OutMin.X <= OutMax.X;
}

bool FViewportScene::GetEntityBounds(MEditor& Editor, MEntity Entity, FVector& OutMin, FVector& OutMax, bool& bOutLoading)
{
    OutMin = {FLT_MAX, FLT_MAX, FLT_MAX};
    OutMax = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    bOutLoading = false;
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    TArray<MEntity> Family{Entity};
    for (int32 Index = 0; Index < Family.Num(); ++Index)
    {
        const MEntity Member = Family[Index];
        Family.Append(Member.GetChildren());
        const FTransformComponent* const Transform = Member.Find<FTransformComponent>();
        if (Transform == nullptr)
        {
            continue;
        }
        FVector Min;
        FVector Max;
        const FStaticMeshComponent* const Mesh = Member.Find<FStaticMeshComponent>();
        const TSharedPtr<MStaticMesh> Loaded = Mesh != nullptr && Mesh->Mesh.IsValid() ? Assets.FindMesh(Mesh->Mesh) : TSharedPtr<MStaticMesh>();
        if (Mesh != nullptr && Mesh->Mesh.IsValid() && !Loaded.IsValid())
        {
            // Asked for now; while the assets still load it may be on its way, and once they stop it has failed
            Assets.RequestMesh(Mesh->Mesh);
            bOutLoading = bOutLoading || Assets.IsLoading();
        }
        if (Loaded.IsValid())
        {
            TransformBox(Transform->World, Loaded->GetBoundsMin(), Loaded->GetBoundsMax(), Min, Max);
        }
        else if (const FSpriteComponent* const Sprite = Member.Find<FSpriteComponent>())
        {
            const float Half = FMath::Max(Sprite->Size.X * Transform->World.Scale.X, Sprite->Size.Y * Transform->World.Scale.Y) * 0.5f;
            Min = Transform->World.Location - FVector{Half, Half, Half};
            Max = Transform->World.Location + FVector{Half, Half, Half};
        }
        else
        {
            continue;
        }
        OutMin = {FMath::Min(OutMin.X, Min.X), FMath::Min(OutMin.Y, Min.Y), FMath::Min(OutMin.Z, Min.Z)};
        OutMax = {FMath::Max(OutMax.X, Max.X), FMath::Max(OutMax.Y, Max.Y), FMath::Max(OutMax.Z, Max.Z)};
    }
    return OutMin.X <= OutMax.X;
}

bool FViewportScene::GetMeshBounds(MEditor& Editor, MWorld& World, FVector& OutMin, FVector& OutMax)
{
    OutMin = {FLT_MAX, FLT_MAX, FLT_MAX};
    OutMax = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    World.Each<FStaticMeshComponent, FTransformComponent>([&OutMin, &OutMax, &Assets](MEntity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
        FVector Min = Transform.World.Location - FVector{100.0f, 100.0f, 100.0f};
        FVector Max = Transform.World.Location + FVector{100.0f, 100.0f, 100.0f};
        if (const TSharedPtr<MStaticMesh> Loaded = Mesh.Mesh.IsValid() ? Assets.FindMesh(Mesh.Mesh) : TSharedPtr<MStaticMesh>(); Loaded.IsValid())
        {
            TransformBox(Transform.World, Loaded->GetBoundsMin(), Loaded->GetBoundsMax(), Min, Max);
        }
        OutMin = {FMath::Min(OutMin.X, Min.X), FMath::Min(OutMin.Y, Min.Y), FMath::Min(OutMin.Z, Min.Z)};
        OutMax = {FMath::Max(OutMax.X, Max.X), FMath::Max(OutMax.Y, Max.Y), FMath::Max(OutMax.Z, Max.Z)}; });
    return OutMin.X <= OutMax.X;
}

void FViewportScene::AddSelectionLines(TArray<FOverlayLine>& Lines, const FViewportData& Data, MEditor& Editor, FColor Accent)
{
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    TArray<MEntity> Shown;
    for (const MEntity Entity : Editor.GetSelectedEntities())
    {
        if (Entity.Has<FTransformComponent>() && (Editor.IsPlaying() || !Editor.IsHiddenInEditor(Entity)))
        {
            Shown.Add(Entity);
        }
    }
    AddEntityLines(Lines, Data, Shown, Editor.GetSelection(), Accent, [&Assets](MEntity Entity, FVector& OutMin, FVector& OutMax)
        {
        const FStaticMeshComponent* const Mesh = Entity.Find<FStaticMeshComponent>();
        const TSharedPtr<MStaticMesh> Loaded = Mesh != nullptr && Mesh->Mesh.IsValid() ? Assets.FindMesh(Mesh->Mesh) : TSharedPtr<MStaticMesh>();
        if (!Loaded.IsValid())
        {
            return false;
        }
        OutMin = Loaded->GetBoundsMin();
        OutMax = Loaded->GetBoundsMax();
        return true; });
}

void FViewportScene::AddEntityLines(TArray<FOverlayLine>& Lines, const FViewportData& Data, TArrayView<const MEntity> Entities, MEntity Primary, FColor Accent, const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds)
{
    // In the flat views the selection is always seen; in perspective the scene hides it, and the main one shows through faintly
    const bool bPerspective = !Data.View.GetPose().IsOrthographic();
    const EDepthTest Depth = bPerspective ? EDepthTest::Tested : EDepthTest::OnTop;

    // A large selection is one box around all of it
    if (Entities.Num() > MaxSelectionShapes)
    {
        FVector Min{FLT_MAX, FLT_MAX, FLT_MAX};
        FVector Max{-FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (const MEntity Entity : Entities)
        {
            const FTransform& World = Entity.Get<FTransformComponent>().World;
            FVector BoxMin = World.Location - FVector::One() * 50.0f;
            FVector BoxMax = World.Location + FVector::One() * 50.0f;
            FVector LocalMin;
            FVector LocalMax;
            if (Data.bShowBounds && FindMeshBounds(Entity, LocalMin, LocalMax))
            {
                TransformBox(World, LocalMin, LocalMax, BoxMin, BoxMax);
            }
            Min = {FMath::Min(Min.X, BoxMin.X), FMath::Min(Min.Y, BoxMin.Y), FMath::Min(Min.Z, BoxMin.Z)};
            Max = {FMath::Max(Max.X, BoxMax.X), FMath::Max(Max.Y, BoxMax.Y), FMath::Max(Max.Z, BoxMax.Z)};
        }
        AddBox(Lines, FTransform::Identity(), Min, Max, Accent, Depth);
        return;
    }

    const FCameraView Camera = Data.View.GetCameraView();
    for (const MEntity Entity : Entities)
    {
        const int32 First = Lines.Num();
        const FTransform& World = Entity.Get<FTransformComponent>().World;
        const float WorldPerPixel = FViewportGizmo::GetWorldPerPixel(Camera, Data.PictureSize, World.Location) * Data.Density;
        const FVector Forward = World.Rotation.RotateVector(FVector::Forward());
        const FVector Right = World.Rotation.RotateVector(FVector::Right());
        const FVector Up = World.Rotation.RotateVector(FVector::Up());

        // A camera with perspective: lines from its eye to the corners of what it sees, for a 16:9 picture
        if (const FCameraComponent* const Lens = Entity.Find<FCameraComponent>(); Lens != nullptr && Lens->Projection == ECameraProjection::Perspective)
        {
            const float HalfHeight = std::tan(FMath::DegreesToRadians(Lens->FieldOfView) * 0.5f);
            const float HalfWidth = HalfHeight * 16.0f / 9.0f;
            const float Near = Lens->NearClip;
            const float Far = FMath::Max(FrustumPixels * WorldPerPixel, Near * 2.0f);
            const auto Corner = [&World, &Forward, &Right, &Up, HalfWidth, HalfHeight](float Distance, float Across, float Above)
            {
                return World.Location + Forward * Distance + Right * (Across * HalfWidth * Distance) + Up * (Above * HalfHeight * Distance);
            };
            const float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const int32 Next = (Index + 1) % 4;
                Lines.Add({World.Location, Corner(Far, Signs[Index][0], Signs[Index][1]), Accent, 1.0f, Depth});
                Lines.Add({Corner(Far, Signs[Index][0], Signs[Index][1]), Corner(Far, Signs[Next][0], Signs[Next][1]), Accent, 1.5f, Depth});
                Lines.Add({Corner(Near, Signs[Index][0], Signs[Index][1]), Corner(Near, Signs[Next][0], Signs[Next][1]), Accent, 1.0f, Depth});
            }

            // A small roof on the far frame's top edge shows which way is up
            const FVector RoofTop = Corner(Far, 0.0f, 1.0f) + Up * (HalfHeight * Far * 0.35f);
            Lines.Add({Corner(Far, -0.3f, 1.0f), RoofTop, Accent, 1.5f, Depth});
            Lines.Add({RoofTop, Corner(Far, 0.3f, 1.0f), Accent, 1.5f, Depth});
        }

        // A sun: an arrow the way its light travels
        if (Entity.Has<FDirectionalLightComponent>())
        {
            const FVector Tip = World.Location + Forward * (SunArrowPixels * WorldPerPixel);
            const float Head = SunArrowPixels * WorldPerPixel * 0.15f;
            Lines.Add({World.Location, Tip, Accent, 1.5f, Depth});
            for (const FVector& Side : {Right, Right * -1.0f, Up, Up * -1.0f})
            {
                Lines.Add({Tip, Tip - Forward * Head + Side * (Head * 0.5f), Accent, 1.5f, Depth});
            }
        }

        // A mesh: its box
        FVector Min;
        FVector Max;
        if (Data.bShowBounds && FindMeshBounds(Entity, Min, Max))
        {
            AddBox(Lines, World, Min, Max, Accent, Depth);
        }

        // The main selection again over everything, faintly, so it is found behind walls
        if (bPerspective && Entity == Primary)
        {
            const int32 Last = Lines.Num();
            for (int32 Index = First; Index < Last; ++Index)
            {
                FOverlayLine Copy = Lines[Index];
                Copy.Color = Copy.Color.WithAlpha(static_cast<uint8>(static_cast<float>(Copy.Color.A) * SeeThroughAlpha));
                Copy.DepthTest = EDepthTest::OnTop;
                Lines.Add(Copy);
            }
        }
    }
}

void FViewportScene::AddBox(TArray<FOverlayLine>& Lines, const FTransform& Transform, const FVector& Min, const FVector& Max, FColor Color, EDepthTest Depth)
{
    for (int32 Edge = 0; Edge < 12; ++Edge)
    {
        // Each edge joins two corners that differ in one axis
        const int32 Axis = Edge / 4;
        const int32 Other = Edge % 4;
        FVector From = Min;
        (&From.X)[(Axis + 1) % 3] = (Other & 1) != 0 ? (&Max.X)[(Axis + 1) % 3] : (&Min.X)[(Axis + 1) % 3];
        (&From.X)[(Axis + 2) % 3] = (Other & 2) != 0 ? (&Max.X)[(Axis + 2) % 3] : (&Min.X)[(Axis + 2) % 3];
        FVector To = From;
        (&To.X)[Axis] = (&Max.X)[Axis];
        Lines.Add({Transform.TransformPosition(From), Transform.TransformPosition(To), Color, 1.5f, Depth});
    }
}

TOptional<float> FViewportScene::IntersectMesh(const FViewRay& Ray, const FTransform& Transform, const FVector& BoundsMin, const FVector& BoundsMax, const FMeshData* Triangles)
{
    // The line in the mesh's own space; its length changes with the scale, so distances stay the world's
    const FVector Scale = Transform.Scale;
    if (FMath::Abs(Scale.X) < 1.0e-6f || FMath::Abs(Scale.Y) < 1.0e-6f || FMath::Abs(Scale.Z) < 1.0e-6f)
    {
        return {};
    }
    const FQuat Inverse = Transform.Rotation.GetNormalized().Inverse();
    const FVector Start = Inverse.RotateVector(Ray.Start - Transform.Location);
    const FVector Direction = Inverse.RotateVector(Ray.Direction);
    const FViewRay Local{.Start = {Start.X / Scale.X, Start.Y / Scale.Y, Start.Z / Scale.Z}, .Direction = {Direction.X / Scale.X, Direction.Y / Scale.Y, Direction.Z / Scale.Z}};

    // A small margin keeps flat boxes, such as a plane's, hittable
    static constexpr float Margin = 0.01f;
    const bool bInside = Local.Start.X >= BoundsMin.X && Local.Start.X <= BoundsMax.X && Local.Start.Y >= BoundsMin.Y && Local.Start.Y <= BoundsMax.Y && Local.Start.Z >= BoundsMin.Z && Local.Start.Z <= BoundsMax.Z;
    const TOptional<float> BoxHit = FMeshes::IntersectBox(Local.Start, FMeshes::GetInverse(Local.Direction), BoundsMin - FVector::One() * Margin, BoundsMax + FVector::One() * Margin, FLT_MAX);
    const bool bBoxHit = !bInside && BoxHit.IsSet();
    const float BoxDistance = bBoxHit ? BoxHit.GetValue() : 0.0f;
    if (!bBoxHit && !bInside)
    {
        return {};
    }
    if (Triangles == nullptr || Triangles->BvhNodes.IsEmpty())
    {
        if (!bBoxHit)
        {
            return {};
        }
        return BoxDistance;
    }

    // The triangles, from a centimeter before the box, so a line that starts far away keeps its precision
    const float Base = bInside ? 0.0f : FMath::Max(BoxDistance - 1.0f / FMath::Max(Local.Direction.Length(), 1.0e-6f), 0.0f);
    const TOptional<float> Hit = FMeshes::Raycast(*Triangles, Local.Start + Local.Direction * Base, Local.Direction, FLT_MAX);
    if (!Hit.IsSet())
    {
        return {};
    }
    return Base + Hit.GetValue();
}

void FViewportScene::TransformBox(const FTransform& Transform, const FVector& Min, const FVector& Max, FVector& OutMin, FVector& OutMax)
{
    OutMin = {FLT_MAX, FLT_MAX, FLT_MAX};
    OutMax = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector Local{(Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z};
        const FVector Point = Transform.TransformPosition(Local);
        OutMin = {FMath::Min(OutMin.X, Point.X), FMath::Min(OutMin.Y, Point.Y), FMath::Min(OutMin.Z, Point.Z)};
        OutMax = {FMath::Max(OutMax.X, Point.X), FMath::Max(OutMax.Y, Point.Y), FMath::Max(OutMax.Z, Point.Z)};
    }
}
