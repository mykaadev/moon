#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FToolViewHit.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSpotLightComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Flipbooks/Components/CFlipbookComponent.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

#include <cfloat>

// How near the mouse must be to a badge to take it, and the selection lines' length
static constexpr float BadgeReach = 12.0f;
static constexpr float FrustumPixels = 80.0f;
static constexpr float SunArrowPixels = 90.0f;

// Past this many selected entities, one box around all of them stands for their lines
static constexpr int32 MaxSelectionShapes = 256;

// How strongly the main selection shows through what hides it, in perspective
static constexpr float SeeThroughAlpha = 0.35f;

bool LViewportSceneLibrary::HasMeshes(MWorld& World)
{
    return World.HasAny<CStaticMeshComponent>();
}

TSharedPtr<const FMeshData> LViewportSceneLibrary::GetPickData(MEditor& Editor, FAssetId Id, bool bWait)
{
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    if (!Assets.FindMesh(Id).IsValid())
    {
        return nullptr;
    }
    MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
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

FMeshHit LViewportSceneLibrary::PickMesh(const FViewportData& Data, MEditor& Editor, FVector2 Pixel, bool bWait)
{
    const FViewportPane& Pane = Data.GetPane();
    const TOptional<FMeshHit> Hit =
        TraceMeshes(Editor, Editor.GetShownWorld(), LViewportGizmoLibrary::GetRay(Pane.View.GetCameraView(), Pane.PictureSize, Pixel),
            Editor.GetLockedInEditor(), bWait);
    return Hit.IsSet() ? Hit.GetValue() : FMeshHit();
}

FVector LViewportSceneLibrary::FindPlacePoint(const FViewportData& Data, MEditor& Editor, MWorld& World, FVector2 Pixel)
{
    const FViewportPane& Pane = Data.GetPane();
    if (const TOptional<FMeshHit> Hit =
            TraceMeshes(Editor, World, LViewportGizmoLibrary::GetRay(Pane.View.GetCameraView(), Pane.PictureSize, Pixel), {}, true);
        Hit.IsSet())
    {
        return Hit->Location;
    }
    return Pane.View.UnprojectToGround(Pixel, Pane.PictureSize);
}

TOptional<FMeshHit> LViewportSceneLibrary::TraceMeshes(
    MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const FEntity> Ignored, bool bWait)
{
    ENGINE_TRACE_SCOPE("Editor.TraceMeshes");

    // The boxes the line meets, nearest first, then the triangles of the nearer ones
    TArray<FMeshCandidate> Candidates = GatherMeshCandidates(Editor, World, Ray, Ignored);
    Candidates.Sort([](const FMeshCandidate& Left, const FMeshCandidate& Right)
    {
        return Left.BoxDistance < Right.BoxDistance;
    });
    TOptional<FMeshHit> Best;
    float BestDistance = FLT_MAX;
    for (const FMeshCandidate& Candidate : Candidates)
    {
        if (Candidate.BoxDistance >= BestDistance)
        {
            break;
        }
        const TSharedPtr<const FMeshData> Triangles =
            Candidate.bPart ? TSharedPtr<const FMeshData>() : GetPickData(Editor, Candidate.Mesh, bWait);
        if (const TOptional<float> Distance =
                IntersectMesh(Ray, Candidate.Transform, Candidate.BoundsMin, Candidate.BoundsMax, Triangles.Get());
            Distance.IsSet() && Distance.GetValue() < BestDistance)
        {
            BestDistance = Distance.GetValue();
            FMeshHit Hit;
            Hit.Entity = Candidate.Entity;
            Hit.Distance = BestDistance;
            Hit.Location = Ray.Start + Ray.Direction * BestDistance;
            Best = Hit;
        }
    }
    return Best;
}

TOptional<FToolViewHit> LViewportSceneLibrary::FindToolHit(MEditor& Editor, const FViewRay& Ray)
{
    // Water lets the mouse through to the ground under it
    MWorld& World = Editor.GetShownWorld();
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    TArray<FEntity> Waters;
    World.Each<CStaticMeshComponent>([&Assets, &Waters](FEntity Entity, const CStaticMeshComponent& Component)
    {
        const TSharedPtr<AStaticMeshAsset> Mesh = Component.Mesh.IsValid() ? Assets.FindMesh(Component.Mesh) : TSharedPtr<AStaticMeshAsset>();
        if (Mesh.IsValid() && Mesh->IsWater())
        {
            Waters.Add(Entity);
        }
    });
    FToolViewHit Hit;
    if (const TOptional<FMeshHit> Found = TraceMeshes(Editor, World, Ray, Waters, true); Found.IsSet())
    {
        Hit.Entity = Found->Entity;
        Hit.Location = Found->Location;
        return Hit;
    }
    if (LMathLibrary::Abs(Ray.Direction.Z) < 1.0e-4f || Ray.Start.Z / Ray.Direction.Z > 0.0f)
    {
        return {};
    }
    Hit.Location = Ray.Start - Ray.Direction * (Ray.Start.Z / Ray.Direction.Z);
    return Hit;
}

TArray<LViewportSceneLibrary::FMeshCandidate> LViewportSceneLibrary::GatherMeshCandidates(
    MEditor& Editor, MWorld& World, const FViewRay& Ray, TArrayView<const FEntity> Ignored)
{
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    const bool bEditWorld = &World == &Editor.GetShownWorld() && !Editor.IsPlaying();
    TArray<FMeshCandidate> Candidates;
    const auto AddCandidate = [&Editor, &Ray, Ignored, &Assets, bEditWorld, &Candidates](FEntity Entity,
                                  const CStaticMeshComponent& Mesh, const CTransformComponent& Transform)
    {
        if (!Mesh.bVisible || !Mesh.Mesh.IsValid() || (bEditWorld && Editor.IsHiddenInEditor(Entity)) || IsUnderAny(Entity, Ignored))
        {
            return;
        }
        FVector Min;
        FVector Max;
        if (!FindMeshBox(Assets, Entity, Min, Max))
        {
            return;
        }
        if (const TOptional<float> Distance = IntersectMesh(Ray, Transform.World, Min, Max, nullptr))
        {
            FMeshCandidate Candidate;
            Candidate.Entity = Entity;
            Candidate.Mesh = Mesh.Mesh;
            Candidate.Transform = Transform.World;
            Candidate.BoundsMin = Min;
            Candidate.BoundsMax = Max;
            Candidate.bPart = !Mesh.Part.IsEmpty();
            Candidate.BoxDistance = Distance.GetValue();
            Candidates.Add(MoveTemp(Candidate));
        }
    };
    World.Each<CStaticMeshComponent, CTransformComponent>(AddCandidate);
    return Candidates;
}

bool LViewportSceneLibrary::IsUnderAny(FEntity Entity, TArrayView<const FEntity> Roots)
{
    for (FEntity Above = Entity; Above.IsValid(); Above = Above.GetParent())
    {
        for (const FEntity Root : Roots)
        {
            if (Above == Root)
            {
                return true;
            }
        }
    }
    return false;
}

TOptional<EBadgePicture> LViewportSceneLibrary::GetBadge(FEntity Entity)
{
    if (Entity.HasComponent<CDirectionalLightComponent>())
    {
        return EBadgePicture::Sun;
    }
    if (Entity.HasComponent<CSkyLightComponent>())
    {
        return EBadgePicture::Sky;
    }
    if (Entity.HasComponent<CPointLightComponent>())
    {
        return EBadgePicture::Point;
    }
    if (Entity.HasComponent<CSpotLightComponent>())
    {
        return EBadgePicture::Spot;
    }
    if (Entity.HasComponent<CCameraComponent>())
    {
        return EBadgePicture::Camera;
    }
    return {};
}

bool LViewportSceneLibrary::NeedsDot(FEntity Entity)
{
    return !Entity.HasComponent<CStaticMeshComponent>() && !Entity.HasComponent<CSpriteComponent>() && !GetBadge(Entity).IsSet();
}

FEntity LViewportSceneLibrary::PickBadge(const FViewportData& Data, MEditor& Editor, FVector2 Pixel)
{
    const FCameraView Camera = Data.GetPane().View.GetCameraView();
    FEntity Best;
    float BestDistance = BadgeReach * Data.Density;
    const auto ConsiderBadge = [&Best, &BestDistance, &Camera, &Data, &Editor, Pixel](FEntity Entity, const CTransformComponent& Transform)
    {
        if (!GetBadge(Entity).IsSet() || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)) || Editor.IsLockedInEditor(Entity))
        {
            return;
        }
        const FCameraPoint Point = Camera.Project(Transform.World.Location, Data.GetPane().PictureSize);
        const float Distance = (Point.Screen - Pixel).Length();
        if (Point.Depth > 1.0f && Distance <= BestDistance)
        {
            Best = Entity;
            BestDistance = Distance;
        }
    };
    Editor.GetShownWorld().Each<CTransformComponent>(ConsiderBadge);
    return Best;
}

bool LViewportSceneLibrary::GetBounds(MEditor& Editor, TArrayView<const FEntity> Entities, FVector& OutMin, FVector& OutMax, bool& bOutLoading)
{
    OutMin = FVector(FLT_MAX, FLT_MAX, FLT_MAX);
    OutMax = FVector(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    bOutLoading = false;
    for (const FEntity Entity : Entities)
    {
        const CTransformComponent* const Transform = Entity.FindComponent<CTransformComponent>();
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
            Min = Transform->World.Location - FVector::One() * 50.0f;
            Max = Transform->World.Location + FVector::One() * 50.0f;
        }
        OutMin = FVector::Min(OutMin, Min);
        OutMax = FVector::Max(OutMax, Max);
    }
    return OutMin.X <= OutMax.X;
}

bool LViewportSceneLibrary::GetEntityBounds(MEditor& Editor, FEntity Entity, FVector& OutMin, FVector& OutMax, bool& bOutLoading)
{
    OutMin = FVector(FLT_MAX, FLT_MAX, FLT_MAX);
    OutMax = FVector(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    bOutLoading = false;
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    TArray<FEntity> Family = {Entity};
    for (int32 Index = 0; Index < Family.Num(); ++Index)
    {
        const FEntity Member = Family[Index];
        Family.Append(Member.GetChildren());
        const CTransformComponent* const Transform = Member.FindComponent<CTransformComponent>();
        if (Transform == nullptr)
        {
            continue;
        }
        FVector Min;
        FVector Max;
        const CStaticMeshComponent* const Mesh = Member.FindComponent<CStaticMeshComponent>();
        if (Mesh != nullptr && Mesh->Mesh.IsValid() && !Assets.FindMesh(Mesh->Mesh).IsValid())
        {
            // Asked for now; while the assets still load it may be on its way
            Assets.RequestMesh(Mesh->Mesh);
            bOutLoading = bOutLoading || Assets.IsLoading();
        }
        FVector MeshMin;
        FVector MeshMax;
        if (FindMeshBox(Assets, Member, MeshMin, MeshMax))
        {
            Transform->World.TransformBox(MeshMin, MeshMax, Min, Max);
        }
        else if (const CSpriteComponent* const Sprite = Member.FindComponent<CSpriteComponent>())
        {
            // Around the entity, as far as its pivot can push the picture away
            const FSpriteShape Shape = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindShape(GetShownSprite(Editor, Member, *Sprite), Transform->World.Scale);
            const float Half = LMathLibrary::Max(LMathLibrary::Abs(Shape.Size.X) * 0.5f + LMathLibrary::Abs(Shape.Middle.X), LMathLibrary::Abs(Shape.Size.Y) * 0.5f + LMathLibrary::Abs(Shape.Middle.Y));
            Min = Transform->World.Location - FVector(Half, Half, Half);
            Max = Transform->World.Location + FVector(Half, Half, Half);
        }
        else if (!Editor.GetTools().ContainsByPredicate([Member, &Min, &Max](const TUniquePtr<MEditorTool>& Tool)
                 {
                     return Tool->FindBounds(Member, Min, Max);
                 }))
        {
            continue;
        }
        OutMin = FVector::Min(OutMin, Min);
        OutMax = FVector::Max(OutMax, Max);
    }
    return OutMin.X <= OutMax.X;
}

CSpriteComponent LViewportSceneLibrary::GetShownSprite(MEditor& Editor, FEntity Entity, const CSpriteComponent& Sprite)
{
    // The game changes the sprite itself while it plays. In the edit world only the copy that shows changes
    CSpriteComponent Shown = Sprite;
    if (Editor.IsPlaying())
    {
        return Shown;
    }
    const float Now = static_cast<float>(Editor.GetApplication().GetRunSeconds());
    const CFlipbookComponent* const Player = Entity.FindComponent<CFlipbookComponent>();
    const FFlipbook* const Flipbook = Player != nullptr && Player->Flipbook.IsValid() ? Editor.GetApplication().GetSubsystem<SFlipbookLibrarySubsystem>().FindFlipbook(Player->Flipbook) : nullptr;
    if (Flipbook != nullptr)
    {
        const float Seconds = Player->Time + (Player->bPlaying ? Now * Player->Speed : 0.0f);
        if (const int32 Frame = LFlipbooksLibrary::GetFrameAt(*Flipbook, Seconds); Frame != IndexNone)
        {
            Shown.Texture = Flipbook->Texture;
            Shown.Piece = Flipbook->Frames[Frame].Piece;
        }
    }
    (void)Editor.GetTools().ContainsByPredicate([Entity, Now, &Shown](const TUniquePtr<MEditorTool>& Tool)
    {
        return Tool->ShowSprite(Entity, Now, Shown);
    });
    return Shown;
}

bool LViewportSceneLibrary::GetMeshBounds(MEditor& Editor, MWorld& World, FVector& OutMin, FVector& OutMax)
{
    OutMin = FVector(FLT_MAX, FLT_MAX, FLT_MAX);
    OutMax = FVector(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    const auto AddMesh = [&OutMin, &OutMax, &Assets](FEntity Entity, const CStaticMeshComponent&, const CTransformComponent& Transform)
    {
        FVector Min = Transform.World.Location - FVector::One() * 100.0f;
        FVector Max = Transform.World.Location + FVector::One() * 100.0f;
        FVector MeshMin;
        FVector MeshMax;
        if (FindMeshBox(Assets, Entity, MeshMin, MeshMax))
        {
            Transform.World.TransformBox(MeshMin, MeshMax, Min, Max);
        }
        OutMin = FVector::Min(OutMin, Min);
        OutMax = FVector::Max(OutMax, Max);
    };
    World.Each<CStaticMeshComponent, CTransformComponent>(AddMesh);
    return OutMin.X <= OutMax.X;
}

void LViewportSceneLibrary::AddSelectionLines(
    TArray<FDebugShape>& Lines, const FViewportData& Data, MEditor& Editor, FColor Accent, FColor BoundsColor)
{
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    TArray<FEntity> Shown;
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        if (Entity.HasComponent<CTransformComponent>() && (Editor.IsPlaying() || !Editor.IsHiddenInEditor(Entity)))
        {
            Shown.Add(Entity);
        }
    }
    const auto FindBounds = [&Assets](FEntity Entity, FVector& OutMin, FVector& OutMax)
    {
        return FindMeshBox(Assets, Entity, OutMin, OutMax);
    };
    AddEntityLines(Lines, Data, Shown, Accent, BoundsColor, FindBounds);
}

FRenderOutline LViewportSceneLibrary::MakeOutline(const FViewportData& Data, MEditor& Editor, FColor Accent)
{
    FRenderOutline Outline;
    Outline.Color = Accent;
    Outline.Scale = Data.Density;
    if (Editor.IsViewingGame())
    {
        return Outline;
    }

    // An entity under a selected one is already outlined with it
    for (const FEntity Entity : Editor.GetSelectedEntities())
    {
        if (!HasSelectedParent(Editor, Entity))
        {
            AddOutlined(Outline.Selected, Entity, INT32_MAX);
        }
    }

    // The hover belongs to the world it was found in
    const FViewportPane& Pane = Data.GetPane();
    const FEntity Hovered = Pane.HoverWorld == Editor.GetShownWorld().GetSerial() ? Pane.HoveredEntity : FEntity();
    if (Hovered.IsValid() && !Editor.IsSelected(Hovered) && !Hovered.HasComponent<CTerrainComponent>()
        && !AddOutlined(Outline.Hovered, Hovered, MaxSelectionShapes))
    {
        Outline.Hovered.Clear();
    }
    return Outline;
}

bool LViewportSceneLibrary::AddOutlined(TArray<uint32>& Numbers, FEntity Entity, int32 Limit)
{
    if (Numbers.Num() >= Limit)
    {
        return false;
    }
    Numbers.Add(Entity.GetNumber());
    for (const FEntity Child : Entity.GetChildren())
    {
        if (!AddOutlined(Numbers, Child, Limit))
        {
            return false;
        }
    }
    return true;
}

bool LViewportSceneLibrary::HasSelectedParent(const MEditor& Editor, FEntity Entity)
{
    for (FEntity Parent = Entity.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
    {
        if (Editor.IsSelected(Parent))
        {
            return true;
        }
    }
    return false;
}

void LViewportSceneLibrary::AddEntityLines(TArray<FDebugShape>& Lines, const FViewportData& Data,
    TArrayView<const FEntity> Entities, FColor Accent, FColor BoundsColor,
    const TFunction<bool(FEntity, FVector&, FVector&)>& FindMeshBounds)
{
    const FViewportPane& Pane = Data.GetPane();
    // In the flat views the selection is always seen; in perspective it shows through
    const bool bPerspective = !Pane.View.GetPose().IsOrthographic();
    FDebugShape Style;
    Style.Type = EDebugShape::Line3D;
    Style.Thickness = 1.5f * Data.Density;
    Style.bOnTop = !bPerspective;
    Style.Color = Accent;
    if (Entities.Num() > MaxSelectionShapes)
    {
        if (Data.bShowBounds)
        {
            FDebugShape Bounds = Style;
            Bounds.Color = BoundsColor;
            AddSelectionBox(Lines, Entities, Bounds, FindMeshBounds);
        }
        return;
    }
    const FCameraView Camera = Pane.View.GetCameraView();
    for (const FEntity Entity : Entities)
    {
        const int32 First = Lines.Num();
        const FTransform& World = Entity.GetComponent<CTransformComponent>().World;
        const float WorldPerPixel = LViewportGizmoLibrary::GetWorldPerPixel(Camera, Pane.PictureSize, World.Location) * Data.Density;
        if (const CCameraComponent* const Lens = Entity.FindComponent<CCameraComponent>();
            Lens != nullptr && Lens->Projection == ECameraProjection::Perspective)
        {
            AddFrustum(Lines, World, *Lens, WorldPerPixel, Data.Density, Style);
        }
        if (Entity.HasComponent<CDirectionalLightComponent>())
        {
            AddSunArrow(Lines, World, WorldPerPixel, Style);
        }
        FVector Min;
        FVector Max;
        if (Data.bShowBounds && FindMeshBounds(Entity, Min, Max))
        {
            AddBox(Lines, World, Min, Max, BoundsColor, Style.Thickness, Style.bOnTop);
        }

        // Again over everything, faintly, so it is found behind walls
        if (bPerspective)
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

void LViewportSceneLibrary::AddSelectionBox(TArray<FDebugShape>& Lines, TArrayView<const FEntity> Entities,
    const FDebugShape& Style,
    const TFunction<bool(FEntity, FVector&, FVector&)>& FindMeshBounds)
{
    // Each entity's mesh box, or a meter around its place
    FVector Min = FVector(FLT_MAX, FLT_MAX, FLT_MAX);
    FVector Max = FVector(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (const FEntity Entity : Entities)
    {
        const FTransform& World = Entity.GetComponent<CTransformComponent>().World;
        FVector BoxMin = World.Location - FVector::One() * 50.0f;
        FVector BoxMax = World.Location + FVector::One() * 50.0f;
        FVector LocalMin;
        FVector LocalMax;
        if (FindMeshBounds(Entity, LocalMin, LocalMax))
        {
            World.TransformBox(LocalMin, LocalMax, BoxMin, BoxMax);
        }
        Min = FVector::Min(Min, BoxMin);
        Max = FVector::Max(Max, BoxMax);
    }
    AddBox(Lines, FTransform::Identity(), Min, Max, Style.Color, Style.Thickness, Style.bOnTop);
}

void LViewportSceneLibrary::AddFrustum(TArray<FDebugShape>& Lines, const FTransform& World, const CCameraComponent& Lens,
    float WorldPerPixel, float Density, const FDebugShape& Style)
{
    // Lines from the eye to the corners of what it sees, for a 16:9 picture, with the near frame thin
    const FVector Forward = World.Rotation.RotateVector(FVector::Forward());
    const FVector Right = World.Rotation.RotateVector(FVector::Right());
    const FVector Up = World.Rotation.RotateVector(FVector::Up());
    const float HalfHeight = LMathLibrary::Tan(LMathLibrary::DegreesToRadians(Lens.FieldOfView) * 0.5f);
    const float HalfWidth = HalfHeight * 16.0f / 9.0f;
    const float Near = Lens.NearClip;
    const float Far = LMathLibrary::Max(FrustumPixels * WorldPerPixel, Near * 2.0f);
    const auto Corner = [&World, &Forward, &Right, &Up, HalfWidth, HalfHeight](float Distance, float Across, float Above)
    {
        return World.Location + Forward * Distance + Right * (Across * HalfWidth * Distance) + Up * (Above * HalfHeight * Distance);
    };
    static constexpr float Signs[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const int32 Next = (Index + 1) % 4;
        AddLine(Lines, Style, World.Location, Corner(Far, Signs[Index][0], Signs[Index][1]), Density);
        AddLine(Lines, Style, Corner(Far, Signs[Index][0], Signs[Index][1]), Corner(Far, Signs[Next][0], Signs[Next][1]), Style.Thickness);
        AddLine(Lines, Style, Corner(Near, Signs[Index][0], Signs[Index][1]), Corner(Near, Signs[Next][0], Signs[Next][1]), Density);
    }

    // A small roof on the far frame's top edge shows which way is up
    const FVector RoofTop = Corner(Far, 0.0f, 1.0f) + Up * (HalfHeight * Far * 0.35f);
    AddLine(Lines, Style, Corner(Far, -0.3f, 1.0f), RoofTop, Style.Thickness);
    AddLine(Lines, Style, RoofTop, Corner(Far, 0.3f, 1.0f), Style.Thickness);
}

void LViewportSceneLibrary::AddSunArrow(TArray<FDebugShape>& Lines, const FTransform& World, float WorldPerPixel, const FDebugShape& Style)
{
    // An arrow the way its light travels
    const FVector Forward = World.Rotation.RotateVector(FVector::Forward());
    const FVector Right = World.Rotation.RotateVector(FVector::Right());
    const FVector Up = World.Rotation.RotateVector(FVector::Up());
    const FVector Tip = World.Location + Forward * (SunArrowPixels * WorldPerPixel);
    const float Head = SunArrowPixels * WorldPerPixel * 0.15f;
    AddLine(Lines, Style, World.Location, Tip, Style.Thickness);
    for (const FVector& Side : {Right, Right * -1.0f, Up, Up * -1.0f})
    {
        AddLine(Lines, Style, Tip, Tip - Forward * Head + Side * (Head * 0.5f), Style.Thickness);
    }
}

void LViewportSceneLibrary::AddLine(TArray<FDebugShape>& Lines, const FDebugShape& Style, const FVector& From, const FVector& To, float Thickness)
{
    FDebugShape& Line = Lines.Emplace(Style);
    Line.From = From;
    Line.To = To;
    Line.Thickness = Thickness;
}

void LViewportSceneLibrary::AddBox(TArray<FDebugShape>& Lines, const FTransform& Transform, const FVector& Min,
    const FVector& Max, FColor Color, float Thickness, bool bOnTop)
{
    const int32 First = Lines.Num();
    const FVector Size = FVector((Max.X - Min.X) * Transform.Scale.X, (Max.Y - Min.Y) * Transform.Scale.Y, (Max.Z - Min.Z) * Transform.Scale.Z);
    LDebugLinesLibrary::AddBox(Lines, Color, Transform.TransformPosition((Min + Max) * 0.5f), Size, Transform.Rotation);
    for (int32 Index = First; Index < Lines.Num(); ++Index)
    {
        Lines[Index].Thickness = Thickness;
        Lines[Index].bOnTop = bOnTop;
    }
}

FColor LViewportSceneLibrary::GetSeeThrough(FColor Color)
{
    return Color.WithAlpha(static_cast<uint8>(static_cast<float>(Color.A) * SeeThroughAlpha));
}

TOptional<float> LViewportSceneLibrary::IntersectMesh(const FViewRay& Ray, const FTransform& Transform,
    const FVector& BoundsMin, const FVector& BoundsMax, const FMeshData* Triangles)
{
    // The line in the mesh's own space; its length changes with the scale
    const FVector Scale = Transform.Scale;
    if (LMathLibrary::Abs(Scale.X) < 1.0e-6f || LMathLibrary::Abs(Scale.Y) < 1.0e-6f || LMathLibrary::Abs(Scale.Z) < 1.0e-6f)
    {
        return {};
    }
    const FQuat Inverse = Transform.Rotation.GetNormalized().Inverse();
    const FVector Start = Inverse.RotateVector(Ray.Start - Transform.Location);
    const FVector Direction = Inverse.RotateVector(Ray.Direction);
    const FViewRay Local = FViewRay(FVector(Start.X / Scale.X, Start.Y / Scale.Y, Start.Z / Scale.Z),
        FVector(Direction.X / Scale.X, Direction.Y / Scale.Y, Direction.Z / Scale.Z));

    // A small margin keeps flat boxes, such as a plane's, hittable
    static constexpr float Margin = 0.01f;
    const bool bInside = Local.Start.X >= BoundsMin.X && Local.Start.X <= BoundsMax.X && Local.Start.Y >= BoundsMin.Y
        && Local.Start.Y <= BoundsMax.Y && Local.Start.Z >= BoundsMin.Z && Local.Start.Z <= BoundsMax.Z;
    const TOptional<float> BoxHit = LMeshesLibrary::IntersectBox(Local.Start, LMeshesLibrary::GetInverse(Local.Direction),
        BoundsMin - FVector::One() * Margin, BoundsMax + FVector::One() * Margin, FLT_MAX);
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

    // The triangles, from a centimeter before the box, so a far line keeps its precision
    const float Base = bInside ? 0.0f : LMathLibrary::Max(BoxDistance - 1.0f / LMathLibrary::Max(Local.Direction.Length(), 1.0e-6f), 0.0f);
    const TOptional<float> Hit = LMeshesLibrary::Raycast(*Triangles, Local.Start + Local.Direction * Base, Local.Direction, FLT_MAX);
    if (!Hit.IsSet())
    {
        return {};
    }
    return Base + Hit.GetValue();
}

bool LViewportSceneLibrary::FindMeshBox(SRenderAssetsSubsystem& Assets, FEntity Entity, FVector& OutMin, FVector& OutMax)
{
    const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>();
    if (Mesh == nullptr || !Mesh->Mesh.IsValid())
    {
        return false;
    }
    const TSharedPtr<AStaticMeshAsset> Loaded = Assets.FindMesh(Mesh->Mesh);
    return Loaded.IsValid() && GetMeshBox(*Loaded, *Mesh, OutMin, OutMax);
}

bool LViewportSceneLibrary::GetMeshBox(const AStaticMeshAsset& Mesh, const CStaticMeshComponent& Component, FVector& OutMin, FVector& OutMax)
{
    if (Component.Part.IsEmpty())
    {
        OutMin = Mesh.GetBoundsMin();
        OutMax = Mesh.GetBoundsMax();
        return true;
    }
    const int32 Part = Mesh.FindPart(LMeshesLibrary::GetPartKey(Component.Part));
    if (Part == IndexNone)
    {
        return false;
    }
    OutMin = Mesh.GetParts()[Part].BoundsMin;
    OutMax = Mesh.GetParts()[Part].BoundsMax;
    return true;
}
