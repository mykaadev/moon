#include "ViewportPanel/Library/FViewportScene.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Assets/MAssetLoader.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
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

// Past this many selected entities, one box around all of them stands for their lines
static constexpr int32 MaxSelectionShapes = 256;

// How strongly the main selection shows through what hides it, in perspective, as a share of its color's alpha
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

void FViewportScene::AddSelectionLines(TArray<FDebugShape>& Lines, const FViewportData& Data, MEditor& Editor, FColor Accent)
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

void FViewportScene::AddEntityLines(TArray<FDebugShape>& Lines, const FViewportData& Data, TArrayView<const MEntity> Entities, MEntity Primary, FColor Accent, const TFunction<bool(MEntity, FVector&, FVector&)>& FindMeshBounds)
{
    // In the flat views the selection is always seen; in perspective the scene hides it, and the main one shows through faintly
    const bool bPerspective = !Data.View.GetPose().IsOrthographic();
    const bool bOnTop = !bPerspective;
    const float Thin = Data.Density;
    const float Thick = 1.5f * Data.Density;
    const auto AddLine = [&Lines, Accent, bOnTop](const FVector& From, const FVector& To, float Thickness)
    {
        Lines.Add({.Kind = EDebugShape::Line3D, .From = From, .To = To, .Thickness = Thickness, .bOnTop = bOnTop, .Color = Accent});
    };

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
        AddBox(Lines, FTransform::Identity(), Min, Max, Accent, Thick, bOnTop);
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
                AddLine(World.Location, Corner(Far, Signs[Index][0], Signs[Index][1]), Thin);
                AddLine(Corner(Far, Signs[Index][0], Signs[Index][1]), Corner(Far, Signs[Next][0], Signs[Next][1]), Thick);
                AddLine(Corner(Near, Signs[Index][0], Signs[Index][1]), Corner(Near, Signs[Next][0], Signs[Next][1]), Thin);
            }

            // A small roof on the far frame's top edge shows which way is up
            const FVector RoofTop = Corner(Far, 0.0f, 1.0f) + Up * (HalfHeight * Far * 0.35f);
            AddLine(Corner(Far, -0.3f, 1.0f), RoofTop, Thick);
            AddLine(RoofTop, Corner(Far, 0.3f, 1.0f), Thick);
        }

        // A sun: an arrow the way its light travels
        if (Entity.Has<FDirectionalLightComponent>())
        {
            const FVector Tip = World.Location + Forward * (SunArrowPixels * WorldPerPixel);
            const float Head = SunArrowPixels * WorldPerPixel * 0.15f;
            AddLine(World.Location, Tip, Thick);
            for (const FVector& Side : {Right, Right * -1.0f, Up, Up * -1.0f})
            {
                AddLine(Tip, Tip - Forward * Head + Side * (Head * 0.5f), Thick);
            }
        }

        // A mesh: its box
        FVector Min;
        FVector Max;
        if (Data.bShowBounds && FindMeshBounds(Entity, Min, Max))
        {
            AddBox(Lines, World, Min, Max, Accent, Thick, bOnTop);
        }

        // The main selection again over everything, faintly, so it is found behind walls
        if (bPerspective && Entity == Primary)
        {
            const int32 Last = Lines.Num();
            for (int32 Index = First; Index < Last; ++Index)
            {
                FDebugShape Copy = Lines[Index];
                Copy.Color = GetSeeThrough(Copy.Color);
                Copy.bOnTop = true;
                Lines.Add(Copy);
            }
        }
    }
}

void FViewportScene::AddBox(TArray<FDebugShape>& Lines, const FTransform& Transform, const FVector& Min, const FVector& Max, FColor Color, float Thickness, bool bOnTop)
{
    const int32 First = Lines.Num();
    const FVector Size{(Max.X - Min.X) * Transform.Scale.X, (Max.Y - Min.Y) * Transform.Scale.Y, (Max.Z - Min.Z) * Transform.Scale.Z};
    FPhysics3DDebug::AddBox(Lines, Color, Transform.TransformPosition((Min + Max) * 0.5f), Size, Transform.Rotation);
    for (int32 Index = First; Index < Lines.Num(); ++Index)
    {
        Lines[Index].Thickness = Thickness;
        Lines[Index].bOnTop = bOnTop;
    }
}

FColor FViewportScene::GetSeeThrough(FColor Color)
{
    return Color.WithAlpha(static_cast<uint8>(static_cast<float>(Color.A) * SeeThroughAlpha));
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
