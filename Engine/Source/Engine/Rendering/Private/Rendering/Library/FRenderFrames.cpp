#include "Rendering/Library/FRenderFrames.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Meshes/MeshesTypes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MPostProcesses.h"
#include "Rendering/MRenderViews.h"
#include "Scenes/Library/FScene.h"
#include "Sprites/MSpriteSheets.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

FRenderFrame FRenderFrames::Build(
    MWorld& World, float Alpha, const MDebugDraw* Debug, const MRenderViews* Views, const MPostProcesses* PostProcesses)
{
    FRenderFrame Frame;
    Frame.Alpha = Alpha;
    FRenderViews::SetMode(
        Debug != nullptr && Views != nullptr ? Views->FindMode(Debug->GetMode()) : MRenderViews::Lit, Frame.Scene);
    Frame.Plane = FScenePlane::Of(World);
    AddCamera(World, Alpha, Frame);
    const FFoundLights Found = AddLights(World, Frame.Scene);
    Frame.bSeveralSuns = Found.SunCount > 1;
    Frame.bSeveralSkies = Found.SkyCount > 1;
    AddLocalLights(World, Alpha, Frame.Lights);

    // A view mode shows the scene's own colors, which a post process would change
    if (PostProcesses != nullptr && Frame.Scene.ViewMode == ESceneViewMode::Lit && Frame.Camera.bValid)
    {
        AddPostProcesses(World, World.FindViewCamera(), *PostProcesses, Frame.Scene);
    }

    Frame.bLightRanges = Debug != nullptr && Debug->IsShown(FRenderViews::RangesCategory);
    Frame.bPartBoxes = Debug != nullptr && Debug->IsShown(FRenderViews::PartsCategory);

    AddSprites(World, Frame.Plane, Alpha, Frame.Sprites);

    // Shipping draws no debug shapes, so it never asks the subsystems for theirs
    if (Debug != nullptr && !ENGINE_BUILD_SHIPPING)
    {
        AddDebugShapes(*Debug, World, Alpha, Frame);
    }

    // A perspective camera shows a 3D scene even when it is empty
    Frame.bScene = Frame.bScene || World.HasAny<FStaticMeshComponent>()
        || (Frame.Camera.bValid && Frame.Scene.IsPerspective());
    return Frame;
}

void FRenderFrames::AddPostProcesses(MWorld& World, MEntity Camera, const MPostProcesses& PostProcesses, FSceneView& View)
{
    const TArray<FPostProcessDesc>& Descs = PostProcesses.GetAll();
    for (int32 Index = 0; Index < Descs.Num(); ++Index)
    {
        FPostProcessRun Run;
        Run.Pass = Index;
        if (Descs[Index].Gather.IsSet() && Descs[Index].Gather(World, Camera, Run.Parameters))
        {
            View.PostProcesses.Add(Run);
        }
    }

    // By order, then by when each registered
    View.PostProcesses.Sort([&Descs](const FPostProcessRun& Left, const FPostProcessRun& Right)
    {
        const int32 LeftOrder = Descs[Left.Pass].Order;
        const int32 RightOrder = Descs[Right.Pass].Order;
        return LeftOrder != RightOrder ? LeftOrder < RightOrder : Left.Pass < Right.Pass;
    });
}

void FRenderFrames::AddSprites(
    MWorld& World, const FScenePlane& Plane, float Alpha, TArray<FRenderSprite>& OutSprites)
{
    // Sprites sorted by draw order, then by shared texture for one batch, then by entity
    const MEntity Settings = FScene::FindSettings(World);
    const FSceneSettingsComponent* const SceneSettings =
        Settings.IsValid() ? Settings.FindComponent<FSceneSettingsComponent>() : nullptr;
    const bool bByHeight = SceneSettings != nullptr && SceneSettings->SpriteSort == ESpriteSort::DrawOrderThenHeight;
    MSpriteSheets* const Sheets = World.FindSubsystem<MSpriteSheets>();
    TArray<FSortedSprite> Sorted;
    World.Each<FSpriteComponent, FTransformComponent>(
        [&Sorted, Sheets, Alpha, Plane](MEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
    {
        if (!Sprite.bVisible || !Sprite.Texture.IsValid() || !Entity.IsActive())
        {
            return;
        }
        // The texture's width lies along the axis whose direction the plane's angle measures
        const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        FSortedSprite Entry;
        Entry.Sprite.Texture = Sprite.Texture;
        Entry.Sprite.Center = Plane.ToPlane(Blended.Location);
        Entry.Sprite.Size = FVector2(Sprite.Size.X * Blended.Scale.X, Sprite.Size.Y * Blended.Scale.Y);
        Entry.Sprite.Angle = Plane.ToPlaneAngle(Blended.Rotation);
        Entry.Sprite.Tint = Sprite.Tint;
        if (const FSpritePiece* const Piece = Sheets != nullptr ? Sheets->FindPiece(Sprite.Texture, Sprite.Piece) : nullptr)
        {
            // Its pivot sits on the entity; the plane counts up where pictures count down
            const FVector2 Offset = MSpriteSheets::GetOffset(Piece, Entry.Sprite.Size);
            const FVector2 Right = FVector2::FromAngle(Entry.Sprite.Angle);
            Entry.Sprite.Center = Entry.Sprite.Center + Right * Offset.X + FVector2(Right.Y, -Right.X) * Offset.Y;
            Entry.Sprite.RegionPosition = Piece->Position;
            Entry.Sprite.RegionSize = Piece->Size;
        }
        Entry.DrawOrder = Sprite.DrawOrder;
        Entry.Number = Entity.GetNumber();
        Sorted.Add(Entry);
    });
    Sorted.Sort([bByHeight](const FSortedSprite& Left, const FSortedSprite& Right)
    {
        return IsDrawnBefore(Left, Right, bByHeight);
    });
    OutSprites.Reserve(Sorted.Num());
    for (const FSortedSprite& Entry : Sorted)
    {
        OutSprites.Add(Entry.Sprite);
    }
}

bool FRenderFrames::IsDrawnBefore(const FSortedSprite& Left, const FSortedSprite& Right, bool bByHeight)
{
    if (Left.DrawOrder != Right.DrawOrder)
    {
        return Left.DrawOrder < Right.DrawOrder;
    }
    if (bByHeight && Left.Sprite.Center.Y != Right.Sprite.Center.Y)
    {
        return Left.Sprite.Center.Y > Right.Sprite.Center.Y;
    }
    if (Left.Sprite.Texture != Right.Sprite.Texture)
    {
        return Left.Sprite.Texture.GetTypeHash() < Right.Sprite.Texture.GetTypeHash();
    }
    return Left.Number < Right.Number;
}

void FRenderFrames::AddDebugShapes(const MDebugDraw& Debug, MWorld& World, float Alpha, FRenderFrame& Frame)
{
    // The subsystems' shapes first, so the ones gameplay asked for draw on top
    World.AddDebugShapes(Debug, Alpha, Frame.DebugShapes);
    for (const FDebugShape& Shape : Debug.GetShapes())
    {
        Frame.DebugShapes.Add(Shape);
    }
    Frame.bScene = Frame.bScene || Frame.DebugShapes.ContainsByPredicate([](const FDebugShape& Shape)
    {
        return Shape.Type == EDebugShape::Line3D || Shape.Type == EDebugShape::Point3D;
    });
}

void FRenderFrames::AddCamera(MWorld& World, float Alpha, FRenderFrame& Frame)
{
    // The active camera with the highest priority
    const MEntity ViewCamera = World.FindViewCamera();
    if (!ViewCamera.IsValid())
    {
        return;
    }
    const FCameraComponent& Camera = ViewCamera.GetComponent<FCameraComponent>();
    const FTransformComponent& Transform = ViewCamera.GetComponent<FTransformComponent>();
    const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
    Frame.Camera.bValid = true;
    Frame.Camera.Center = Frame.Plane.ToPlane(Blended.Location);
    Frame.Camera.ViewSize = FMath::Max(Camera.ViewSize, 1.0f);
    FSceneView& View = Frame.Scene;
    View.Eye = Blended.Location;
    View.Rotation = Blended.Rotation;
    View.Projection = Camera.Projection;
    View.FieldOfView = Camera.FieldOfView;
    View.ViewSize = FMath::Max(Camera.ViewSize, 1.0f);
    View.NearClip = Camera.NearClip;
    static constexpr double Around = static_cast<double>(FSceneView::TimeAround);
    View.Time = static_cast<float>(World.GetTime() - FMath::Floor(World.GetTime() / Around) * Around);
    View.Exposure = Camera.Exposure;
    View.BloomIntensity = Camera.BloomIntensity;
}

TOptional<FCameraView> FRenderFrames::GetCameraView(const FRenderFrame& Frame, FVector2 PictureSize)
{
    if (!Frame.Camera.bValid)
    {
        return {};
    }
    if (!Frame.Scene.IsPerspective())
    {
        return GetPlaneView(Frame, PictureSize);
    }

    // The renderer's lens: the picture's height spans the vertical field of view
    const FSceneView& Scene = Frame.Scene;
    const float HalfAngle = FMath::DegreesToRadians(Scene.FieldOfView) * 0.5f;
    const float FocalPerHeight = 0.5f * FMath::Cos(HalfAngle) / FMath::Sin(HalfAngle);
    return FCameraView::Perspective(Scene.Eye, Scene.Rotation.RotateVector(FVector::Forward()),
        Scene.Rotation.RotateVector(FVector::Right()), Scene.Rotation.RotateVector(FVector::Up()), FocalPerHeight);
}

FCameraView FRenderFrames::GetPlaneView(const FRenderFrame& Frame, FVector2 PictureSize)
{
    return FCameraView::FacingPlane(
        Frame.Plane, Frame.Camera.Center, FMath::Min(PictureSize.X, PictureSize.Y) / Frame.Camera.ViewSize);
}

FRenderFrames::FFoundLights FRenderFrames::AddLights(MWorld& World, FSceneView& View)
{
    // The brightest sun and the brightest sky
    FFoundLights Found;
    float BrightestSun = -1.0f;
    float BrightestSky = -1.0f;
    World.Each<FDirectionalLightComponent, FTransformComponent>(
        [&View, &BrightestSun, &Found](
            MEntity Entity, const FDirectionalLightComponent& Light, const FTransformComponent& Transform)
    {
        if (Entity.IsActive() && Light.Illuminance > 0.0f)
        {
            ++Found.SunCount;
        }
        if (Entity.IsActive() && Light.Illuminance > BrightestSun)
        {
            BrightestSun = Light.Illuminance;
            Found.bAny = true;
            View.SunDirection = Transform.World.Rotation.RotateVector(FVector::Forward());
            View.SunLight = FLinearColor::FromColor(Light.Color) * Light.Illuminance;
            View.bSunShadows = Light.bCastShadows && Light.Illuminance > 0.0f;
            View.Shadows = Light.Shadows;
        }
    });
    World.Each<FSkyLightComponent>(
        [&View, &BrightestSky, &Found](MEntity Entity, const FSkyLightComponent& Light)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        ++Found.SkyCount;
        if (Light.Luminance > BrightestSky)
        {
            BrightestSky = Light.Luminance;
            Found.bAny = true;
            View.SkyLight = FLinearColor::FromColor(Light.Color) * Light.Luminance;
            View.GroundAlbedo = FLinearColor::FromColor(Light.GroundColor);
        }
    });
    World.AddToView(View);
    Found.bAny = Found.bAny || View.Sky.IsSet();
    return Found;
}

void FRenderFrames::AddLocalLights(
    MWorld& World, float Alpha, TArray<FRenderLight>& OutLights, const TFunction<bool(MEntity)>& IsShown)
{
    World.Each<FPointLightComponent, FTransformComponent>(
        [&OutLights, &IsShown, Alpha](
            MEntity Entity, const FPointLightComponent& Light, const FTransformComponent& Transform)
    {
        if (Entity.IsActive() && Light.Intensity > 0.0f && (!IsShown.IsSet() || IsShown(Entity)))
        {
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            OutLights.Add(MakeLight(Blended.Location, FVector::Forward(), FLinearColor::FromColor(Light.Color),
                Light.Intensity, Light.Range, 0.0f, 180.0f));
        }
    });
    World.Each<FSpotLightComponent, FTransformComponent>(
        [&OutLights, &IsShown, Alpha](
            MEntity Entity, const FSpotLightComponent& Light, const FTransformComponent& Transform)
    {
        if (Entity.IsActive() && Light.Intensity > 0.0f && (!IsShown.IsSet() || IsShown(Entity)))
        {
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            const FVector Axis = Blended.Rotation.RotateVector(FVector::Forward());
            OutLights.Add(MakeLight(Blended.Location, Axis, FLinearColor::FromColor(Light.Color), Light.Intensity,
                Light.Range, Light.InnerConeAngle, Light.OuterConeAngle));
        }
    });
}

void FRenderFrames::AddMeshLights(
    TArrayView<const FMeshLight> Lights, const FRenderMesh& Mesh, TArray<FRenderLight>& OutLights)
{
    if (Mesh.EmissiveScale <= 0.0f)
    {
        return;
    }
    for (const FMeshLight& Light : Lights)
    {
        const FVector Axis = Mesh.Transform.TransformVector(Light.Direction).GetSafeNormal();
        OutLights.Add(MakeLight(Mesh.Transform.TransformPosition(Light.Position), Axis, Light.Color, Light.Intensity,
            Light.Range, Light.InnerConeAngle, Light.OuterConeAngle));
    }
}

FRenderLight FRenderFrames::MakeLight(const FVector& Position, const FVector& Direction, const FLinearColor& Color,
    float Candela, float Range, float InnerConeAngle, float OuterConeAngle)
{
    // Without a range, a light ends where it falls to 1 lux
    static constexpr float CentimetersPerMeter = 100.0f;
    const FLinearColor Intensity = FLinearColor(Color.R * Candela, Color.G * Candela, Color.B * Candela, 1.0f);
    const float Brightest = FMath::Max(Intensity.R, FMath::Max(Intensity.G, Intensity.B));
    FRenderLight Light;
    Light.Position = Position;
    Light.Direction = Direction;
    Light.Intensity = Intensity;
    Light.Range = Range > 0.0f ? Range : CentimetersPerMeter * FMath::Sqrt(FMath::Max(Brightest, 0.0f));

    // An outer cone of 180 degrees shines all around; fades need at least a small step
    static constexpr float SmallestFade = 1.0e-4f;
    if (OuterConeAngle < 180.0f)
    {
        const float Outer = FMath::Clamp(OuterConeAngle, 0.0f, 90.0f);
        Light.CosInner = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(InnerConeAngle, 0.0f, Outer)));
        Light.CosOuter = FMath::Min(FMath::Cos(FMath::DegreesToRadians(Outer)), Light.CosInner - SmallestFade);
    }
    return Light;
}
