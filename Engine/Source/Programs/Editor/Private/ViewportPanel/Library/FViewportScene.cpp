#include "ViewportPanel/Library/FViewportScene.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Profiling/MTraceScope.h"
#include "Rendering/Library/FGltfFile.h"
#include "Rendering/MStaticMesh.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "World/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <cfloat>
#include <cmath>

// A mesh with more triangles than this shows its box in the wireframe view
static constexpr int32 MostWireframeTriangles = 20000;

// How near the mouse must be to a badge to take it, and how long the selection's lines are, in UI pixels
static constexpr float BadgeReach = 12.0f;
static constexpr float FrustumPixels = 80.0f;
static constexpr float SunArrowPixels = 90.0f;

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

FSceneView FViewportScene::MakeSceneView(MWorld& World, const MEditorViewCamera& View, FVector2 PictureSize, EViewMode Mode)
{
    FSceneView Scene;
    Scene.Eye = View.GetPose().GetEye();
    Scene.Rotation = View.GetPose().GetRotation();
    Scene.Projection = View.GetPose().IsOrthographic() ? ECameraProjection::Orthographic : ECameraProjection::Perspective;
    Scene.FieldOfView = View.GetFieldOfView();
    Scene.ViewSize = FMath::Max(FMath::Min(PictureSize.X, PictureSize.Y), 1.0f) / FMath::Max(View.GetPose().PixelsPerCentimeter, 1.0e-6f);
    Scene.NearClip = 2.0f;

    // Unlit: an even light of 1.2 nits shown at exposure value 0 gives each surface its base color
    if (Mode == EViewMode::Unlit)
    {
        Scene.SunLight = {0.0f, 0.0f, 0.0f, 1.0f};
        Scene.SkyLight = {1.2f, 1.2f, 1.2f, 1.0f};
        Scene.bAutoExposure = false;
        Scene.ExposureValue = 0.0f;
        Scene.ExposureCompensation = 0.0f;
        Scene.Tonemapper = ETonemapper::PbrNeutral;
        return Scene;
    }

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
        FRenderFrames::CopyExposure(*SceneCamera, Scene);
    }
    else
    {
        Scene.bAutoExposure = true;
        Scene.AdaptationSpeed = 3.0f;
    }

    // The scene's lights, or a sun and a sky, so a new scene is never black
    if (!FRenderFrames::AddLights(World, Scene))
    {
        Scene.SunDirection = DefaultSunDirection.GetSafeNormal();
        Scene.SunLight = FLinearColor::FromColor(FColor::FromHex(0xFFF2DF)) * DefaultSunLux;
        Scene.SkyLight = FLinearColor::FromColor(FColor::FromHex(0xBBD4FF)) * DefaultSkyNits;
    }
    return Scene;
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

        // An entity that is off shows darkly in the editor, so it can still be found
        FColor Tint = Mesh.Tint;
        if (!Entity.IsActive())
        {
            Tint = {static_cast<uint8>(Tint.R / 3), static_cast<uint8>(Tint.G / 3), static_cast<uint8>(Tint.B / 3), Tint.A};
        }
        Meshes.Add({.Mesh = Mesh.Mesh, .Transform = Transform.World, .Tint = Tint}); });
    return Meshes;
}

TArray<FGridLine> FViewportScene::GetWireframe(FViewportData& Data, MEditor& Editor, TArrayView<const FRenderMesh> Meshes, FColor Color)
{
    TArray<FGridLine> Lines;
    const FCameraView Camera = Data.View.GetCameraView();
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    const auto Add = [&Lines, &Camera, &Data, Color](const FVector& From, const FVector& To)
    {
        FVector2 Start;
        FVector2 End;
        if (ProjectLine(Camera, Data.PictureSize, From, To, Start, End))
        {
            Lines.Add({.From = Start, .To = End, .Color = Color});
        }
    };
    for (const FRenderMesh& Entry : Meshes)
    {
        const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Entry.Mesh);
        if (!Mesh.IsValid())
        {
            Assets.RequestMesh(Entry.Mesh);
            continue;
        }
        const FPickMesh* const Triangles = FindPickMesh(Data, Editor, Entry.Mesh);
        if (Triangles != nullptr && !Triangles->Indices.IsEmpty() && Triangles->Indices.Num() / 3 <= MostWireframeTriangles)
        {
            for (int32 Index = 0; Index + 2 < Triangles->Indices.Num(); Index += 3)
            {
                const FVector Corners[] = {Entry.Transform.TransformPosition(Triangles->Positions[static_cast<int32>(Triangles->Indices[Index])]),
                    Entry.Transform.TransformPosition(Triangles->Positions[static_cast<int32>(Triangles->Indices[Index + 1])]),
                    Entry.Transform.TransformPosition(Triangles->Positions[static_cast<int32>(Triangles->Indices[Index + 2])])};
                Add(Corners[0], Corners[1]);
                Add(Corners[1], Corners[2]);
                Add(Corners[2], Corners[0]);
            }
            continue;
        }

        // Too many triangles, or none read: the box
        const FVector Min = Mesh->GetBoundsMin();
        const FVector Max = Mesh->GetBoundsMax();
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
            Add(Entry.Transform.TransformPosition(From), Entry.Transform.TransformPosition(To));
        }
    }
    return Lines;
}

const FPickMesh* FViewportScene::FindPickMesh(FViewportData& Data, MEditor& Editor, FAssetId Id)
{
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    const TSharedPtr<MStaticMesh> Mesh = Assets.FindMesh(Id);
    if (!Mesh.IsValid())
    {
        return nullptr;
    }
    if (const FPickMesh* const Found = Data.PickMeshes.Find(Id); Found != nullptr && Found->Source.Pin().Get() == Mesh.Get())
    {
        return Found;
    }

    // The renderer keeps no triangles on the CPU, so they are read from the file once more; a
    // file that cannot be read keeps an empty entry, and the mesh is picked by its box
    FPickMesh Read;
    Read.Source = Mesh;
    if (const TResult<FString> Path = Assets.FindSourcePath(Id, EAssetType::Mesh); Path.IsOk())
    {
        if (TResult<FMeshData> Loaded = FGltfFile::Load(Path.GetValue()); Loaded.IsOk())
        {
            Read.Positions.Reserve(Loaded->Vertices.Num());
            for (const FMeshVertex& Vertex : Loaded->Vertices)
            {
                Read.Positions.Add(Vertex.Position);
            }
            Read.Indices = MoveTemp(Loaded->Indices);
        }
    }
    return &Data.PickMeshes.Add(Id, MoveTemp(Read));
}

FMeshHit FViewportScene::PickMesh(FViewportData& Data, MEditor& Editor, FVector2 Pixel)
{
    const TOptional<FMeshHit> Hit = TraceMeshes(Data, Editor, FViewportGizmo::GetRay(Data.View.GetCameraView(), Data.PictureSize, Pixel), {});
    return Hit.IsSet() ? Hit.GetValue() : FMeshHit();
}

FVector FViewportScene::FindPlacePoint(FViewportData& Data, MEditor& Editor, FVector2 Pixel)
{
    if (const TOptional<FMeshHit> Hit = TraceMeshes(Data, Editor, FViewportGizmo::GetRay(Data.View.GetCameraView(), Data.PictureSize, Pixel), {}); Hit.IsSet())
    {
        return Hit->Location;
    }
    return Data.View.UnprojectToGround(Pixel, Data.PictureSize);
}

TOptional<FMeshHit> FViewportScene::TraceMeshes(FViewportData& Data, MEditor& Editor, const FViewRay& Ray, TArrayView<const MEntity> Ignored)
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
    Editor.GetShownWorld().Each<FStaticMeshComponent, FTransformComponent>([&Candidates, &Editor, &Assets, &Ray, Ignored](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
        if (!Mesh.bVisible || !Mesh.Mesh.IsValid() || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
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
        if (const TOptional<float> Distance = IntersectMesh(Ray, Candidate.Transform, Candidate.BoundsMin, Candidate.BoundsMax, FindPickMesh(Data, Editor, Candidate.Mesh));
            Distance.IsSet() && Distance.GetValue() < BestDistance)
        {
            BestDistance = Distance.GetValue();
            Best = FMeshHit{.Entity = Candidate.Entity, .Distance = BestDistance, .Location = Ray.Start + Ray.Direction * BestDistance};
        }
    }
    return Best;
}

MEntity FViewportScene::PickBadge(const FViewportData& Data, MEditor& Editor, FVector2 Pixel)
{
    const FCameraView Camera = Data.View.GetCameraView();
    MEntity Best;
    float BestDistance = BadgeReach * Data.Density;
    Editor.GetShownWorld().Each<FTransformComponent>([&Best, &BestDistance, &Camera, &Data, &Editor, Pixel](MEntity Entity, const FTransformComponent& Transform)
        {
        const bool bBadge = Entity.Has<FDirectionalLightComponent>() || Entity.Has<FSkyLightComponent>() || Entity.Has<FCameraComponent>();
        if (!bBadge || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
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
    const FCameraView Camera = Data.View.GetCameraView();
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    for (const MEntity Entity : Editor.GetSelectedEntities())
    {
        const FTransformComponent* const Transform = Entity.Find<FTransformComponent>();
        if (Transform == nullptr || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
        {
            continue;
        }
        const FTransform& World = Transform->World;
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
            const auto Corner = [&World, &Forward, &Right, &Up, HalfWidth, HalfHeight](float Depth, float Across, float Above)
            {
                return World.Location + Forward * Depth + Right * (Across * HalfWidth * Depth) + Up * (Above * HalfHeight * Depth);
            };
            const float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const int32 Next = (Index + 1) % 4;
                AddLine(Lines, Data, World.Location, Corner(Far, Signs[Index][0], Signs[Index][1]), Accent, 1.0f);
                AddLine(Lines, Data, Corner(Far, Signs[Index][0], Signs[Index][1]), Corner(Far, Signs[Next][0], Signs[Next][1]), Accent, 1.5f);
                AddLine(Lines, Data, Corner(Near, Signs[Index][0], Signs[Index][1]), Corner(Near, Signs[Next][0], Signs[Next][1]), Accent, 1.0f);
            }

            // A small roof on the far frame's top edge shows which way is up
            const FVector RoofLeft = Corner(Far, -0.3f, 1.0f);
            const FVector RoofRight = Corner(Far, 0.3f, 1.0f);
            const FVector RoofTop = Corner(Far, 0.0f, 1.0f) + Up * (HalfHeight * Far * 0.35f);
            AddLine(Lines, Data, RoofLeft, RoofTop, Accent, 1.5f);
            AddLine(Lines, Data, RoofTop, RoofRight, Accent, 1.5f);
        }

        // A sun: an arrow the way its light travels
        if (Entity.Has<FDirectionalLightComponent>())
        {
            const FVector Tip = World.Location + Forward * (SunArrowPixels * WorldPerPixel);
            AddLine(Lines, Data, World.Location, Tip, Accent, 1.5f);
            const float Head = SunArrowPixels * WorldPerPixel * 0.15f;
            AddLine(Lines, Data, Tip, Tip - Forward * Head + Right * (Head * 0.5f), Accent, 1.5f);
            AddLine(Lines, Data, Tip, Tip - Forward * Head - Right * (Head * 0.5f), Accent, 1.5f);
            AddLine(Lines, Data, Tip, Tip - Forward * Head + Up * (Head * 0.5f), Accent, 1.5f);
            AddLine(Lines, Data, Tip, Tip - Forward * Head - Up * (Head * 0.5f), Accent, 1.5f);
        }

        // A mesh: its box
        if (const FStaticMeshComponent* const Mesh = Entity.Find<FStaticMeshComponent>(); Data.bShowBounds && Mesh != nullptr && Mesh->Mesh.IsValid())
        {
            if (const TSharedPtr<MStaticMesh> Loaded = Assets.FindMesh(Mesh->Mesh); Loaded.IsValid())
            {
                AddBox(Lines, Data, World, Loaded->GetBoundsMin(), Loaded->GetBoundsMax(), Accent);
            }
        }
    }
}

void FViewportScene::AddBox(TArray<FOverlayLine>& Lines, const FViewportData& Data, const FTransform& Transform, const FVector& Min, const FVector& Max, FColor Color)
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
        AddLine(Lines, Data, Transform.TransformPosition(From), Transform.TransformPosition(To), Color, 1.5f);
    }
}

void FViewportScene::AddLine(TArray<FOverlayLine>& Lines, const FViewportData& Data, const FVector& From, const FVector& To, FColor Color, float Width)
{
    FVector2 Start;
    FVector2 End;
    if (ProjectLine(Data.View.GetCameraView(), Data.PictureSize, From, To, Start, End))
    {
        Lines.Add({.From = Start / Data.Density, .To = End / Data.Density, .Color = Color, .Width = Width});
    }
}

bool FViewportScene::ProjectLine(const FCameraView& Camera, FVector2 PictureSize, const FVector& From, const FVector& To, FVector2& OutFrom, FVector2& OutTo)
{
    FVector Start = From;
    FVector End = To;
    if (!Camera.bOrthographic)
    {
        // The part nearer than a centimeter in front of the eye is cut off
        static constexpr float Near = 1.0f;
        const float StartDepth = FVector::DotProduct(From - Camera.Location, Camera.Forward);
        const float EndDepth = FVector::DotProduct(To - Camera.Location, Camera.Forward);
        if (StartDepth < Near && EndDepth < Near)
        {
            return false;
        }
        if (StartDepth < Near)
        {
            Start = From + (To - From) * ((Near - StartDepth) / (EndDepth - StartDepth));
        }
        else if (EndDepth < Near)
        {
            End = To + (From - To) * ((Near - EndDepth) / (StartDepth - EndDepth));
        }
    }
    OutFrom = Camera.Project(Start, PictureSize).Screen;
    OutTo = Camera.Project(End, PictureSize).Screen;
    return true;
}

bool FViewportScene::IntersectBox(const FViewRay& Ray, const FVector& Min, const FVector& Max, float& OutDistance)
{
    // Where the line enters and leaves each pair of faces; it is in the box where all three overlap
    static constexpr float Margin = 0.01f;
    float Enter = -FLT_MAX;
    float Leave = FLT_MAX;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        const float Start = (&Ray.Start.X)[Axis];
        const float Direction = (&Ray.Direction.X)[Axis];
        const float Low = (&Min.X)[Axis] - Margin;
        const float High = (&Max.X)[Axis] + Margin;
        if (FMath::Abs(Direction) < 1.0e-12f)
        {
            if (Start < Low || Start > High)
            {
                return false;
            }
            continue;
        }
        float First = (Low - Start) / Direction;
        float Second = (High - Start) / Direction;
        if (First > Second)
        {
            const float Swap = First;
            First = Second;
            Second = Swap;
        }
        Enter = FMath::Max(Enter, First);
        Leave = FMath::Min(Leave, Second);
        if (Enter > Leave)
        {
            return false;
        }
    }
    if (Enter < 0.0f)
    {
        return false;
    }
    OutDistance = Enter;
    return true;
}

bool FViewportScene::IntersectTriangle(const FViewRay& Ray, const FVector& A, const FVector& B, const FVector& C, float& OutDistance)
{
    // The point in the triangle's own coordinates, U along AB and V along AC, from both sides
    const FVector First = B - A;
    const FVector Second = C - A;
    const FVector Across = FVector::CrossProduct(Ray.Direction, Second);
    const float Determinant = FVector::DotProduct(First, Across);
    if (FMath::Abs(Determinant) < 1.0e-12f)
    {
        return false;
    }
    const float Inverse = 1.0f / Determinant;
    const FVector FromA = Ray.Start - A;
    const float U = FVector::DotProduct(FromA, Across) * Inverse;
    if (U < 0.0f || U > 1.0f)
    {
        return false;
    }
    const FVector Up = FVector::CrossProduct(FromA, First);
    const float V = FVector::DotProduct(Ray.Direction, Up) * Inverse;
    if (V < 0.0f || U + V > 1.0f)
    {
        return false;
    }
    const float Distance = FVector::DotProduct(Second, Up) * Inverse;
    if (Distance <= 0.0f)
    {
        return false;
    }
    OutDistance = Distance;
    return true;
}

TOptional<float> FViewportScene::IntersectMesh(const FViewRay& Ray, const FTransform& Transform, const FVector& BoundsMin, const FVector& BoundsMax, const FPickMesh* Triangles)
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

    float BoxDistance = 0.0f;
    const bool bInside = Local.Start.X >= BoundsMin.X && Local.Start.X <= BoundsMax.X && Local.Start.Y >= BoundsMin.Y && Local.Start.Y <= BoundsMax.Y && Local.Start.Z >= BoundsMin.Z && Local.Start.Z <= BoundsMax.Z;
    const bool bBoxHit = IntersectBox(Local, BoundsMin, BoundsMax, BoxDistance);
    if (!bBoxHit && !bInside)
    {
        return {};
    }
    if (Triangles == nullptr || Triangles->Indices.IsEmpty())
    {
        if (!bBoxHit)
        {
            return {};
        }
        return BoxDistance;
    }

    // The triangles, from a centimeter before the box, so a line that starts far away keeps its precision
    const float Base = bInside ? 0.0f : FMath::Max(BoxDistance - 1.0f / FMath::Max(Local.Direction.Length(), 1.0e-6f), 0.0f);
    const FViewRay Near{.Start = Local.Start + Local.Direction * Base, .Direction = Local.Direction};
    float Best = FLT_MAX;
    const int32 Corners = Triangles->Positions.Num();
    for (int32 Index = 0; Index + 2 < Triangles->Indices.Num(); Index += 3)
    {
        const int32 A = static_cast<int32>(Triangles->Indices[Index]);
        const int32 B = static_cast<int32>(Triangles->Indices[Index + 1]);
        const int32 C = static_cast<int32>(Triangles->Indices[Index + 2]);
        float Distance = 0.0f;
        if (A < Corners && B < Corners && C < Corners && IntersectTriangle(Near, Triangles->Positions[A], Triangles->Positions[B], Triangles->Positions[C], Distance))
        {
            Best = FMath::Min(Best, Distance);
        }
    }
    if (Best == FLT_MAX)
    {
        return {};
    }
    return Base + Best;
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
