#include "Rendering/Library/FRenderFrames.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Meshes/MeshesTypes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Scenes/Library/FScene.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

FRenderFrame FRenderFrames::Build(MWorld& World, float Alpha, const MDebugDraw* Debug)
{
    FRenderFrame Frame;
    Frame.Alpha = Alpha;
    Frame.Plane = FScenePlane::Of(World);
    AddCamera(World, Alpha, Frame);
    Frame.Scene.ViewMode = FRenderViews::FindMode(Debug != nullptr ? Debug->GetMode() : FStringView());
    int32 SunCount = 0;
    int32 SkyCount = 0;
    AddLights(World, Frame.Scene, SunCount, SkyCount);
    Frame.bSeveralSuns = SunCount > 1;
    Frame.bSeveralSkies = SkyCount > 1;
    AddLocalLights(World, Alpha, Frame.Lights);

    Frame.bLightRanges = Debug != nullptr && Debug->IsShown(FRenderViews::RangesCategory);
    Frame.bPartBoxes = Debug != nullptr && Debug->IsShown(FRenderViews::PartsCategory);
    Frame.Scene.bCascadeVolumes = Debug != nullptr && Debug->IsShown(FRenderViews::VolumesCategory);

    AddSprites(World, Alpha, Frame.Sprites);

    if (Debug != nullptr)
    {
        AddDebugShapes(*Debug, World, Frame.DebugShapes);
    }

    // A camera with perspective shows a 3D scene even before anything is in it, so its exposure and bloom keep working
    const bool bShapes3D = Frame.DebugShapes.ContainsByPredicate([](const FDebugShape& Shape)
        { return Shape.Kind == EDebugShape::Line3D || Shape.Kind == EDebugShape::Point3D; });
    Frame.bScene = World.HasAny<FStaticMeshComponent>() || bShapes3D
        || (Frame.Camera.bValid && Frame.Scene.Projection == ECameraProjection::Perspective);
    return Frame;
}

void FRenderFrames::AddSprites(MWorld& World, float Alpha, TArray<FRenderSprite>& OutSprites)
{
    // The sprites, sorted by draw order; of equal ones, as the scene's sort says, then those that
    // share a texture together, so they draw in one batch, then by entity, the same every frame
    const MEntity Settings = FScene::FindSettings(World);
    const FSceneSettingsComponent* const SceneSettings =
        Settings.IsValid() ? Settings.Find<FSceneSettingsComponent>() : nullptr;
    const bool bByHeight = SceneSettings != nullptr && SceneSettings->SpriteSort == ESpriteSort::DrawOrderThenHeight;
    const FScenePlane Plane = FScenePlane::Of(World);
    struct FSortedSprite final
    {
        /** The sprite as it is drawn */
        FRenderSprite Sprite;

        /** Its draw order, and its entity's number */
        int32 DrawOrder = 0;
        uint32 Number = 0;
    };
    TArray<FSortedSprite> Sorted;
    World.Each<FSpriteComponent, FTransformComponent>(
        [&Sorted, Alpha, Plane](MEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
        {
            if (!Sprite.bVisible || !Sprite.Texture.IsValid() || !Entity.IsActive())
            {
                return;
            }
            // The texture's width lies along the axis whose direction the plane's angle measures
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            Sorted.Add({.Sprite = {.Texture = Sprite.Texture,
                            .Center = Plane.ToPlane(Blended.Location),
                            .Size = {Sprite.Size.X * Blended.Scale.X, Sprite.Size.Y * Blended.Scale.Y},
                            .Angle = Plane.ToPlaneAngle(Blended.Rotation),
                            .Tint = Sprite.Tint,
                            .RegionPosition = Sprite.RegionPosition,
                            .RegionSize = Sprite.RegionSize},
                .DrawOrder = Sprite.DrawOrder,
                .Number = Entity.GetNumber()});
        });
    Sorted.Sort(
        [bByHeight](const FSortedSprite& Left, const FSortedSprite& Right)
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
        });
    OutSprites.Reserve(Sorted.Num());
    for (const FSortedSprite& Entry : Sorted)
    {
        OutSprites.Add(Entry.Sprite);
    }
}

void FRenderFrames::AddDebugShapes(const MDebugDraw& Debug, const MWorld& World, TArray<FDebugShape>& OutShapes)
{
    World.AddDebugShapes(Debug, OutShapes);
    for (const FDebugShape& Shape : Debug.GetShapes())
    {
        OutShapes.Add(Shape);
    }
}

void FRenderFrames::AddCamera(MWorld& World, float Alpha, FRenderFrame& Frame)
{
    // The active camera with the highest priority
    const MEntity ViewCamera = World.FindViewCamera();
    if (!ViewCamera.IsValid())
    {
        return;
    }
    const FCameraComponent& Camera = ViewCamera.Get<FCameraComponent>();
    const FTransformComponent& Transform = ViewCamera.Get<FTransformComponent>();
    const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
    Frame.Camera = {
        .bValid = true, .Center = Frame.Plane.ToPlane(Blended.Location), .ViewSize = FMath::Max(Camera.ViewSize, 1.0f)};
    FSceneView& View = Frame.Scene;
    View.Eye = Blended.Location;
    View.Rotation = Blended.Rotation;
    View.Projection = Camera.Projection;
    View.FieldOfView = Camera.FieldOfView;
    View.ViewSize = FMath::Max(Camera.ViewSize, 1.0f);
    View.NearClip = Camera.NearClip;
    View.Exposure = Camera.Exposure;
    View.BloomIntensity = Camera.BloomIntensity;
}

TOptional<FCameraView> FRenderFrames::GetCameraView(const FRenderFrame& Frame, FVector2 PictureSize)
{
    if (!Frame.Camera.bValid)
    {
        return {};
    }
    if (Frame.Scene.Projection != ECameraProjection::Perspective)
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

bool FRenderFrames::AddLights(MWorld& World, FSceneView& View, int32& OutSunCount, int32& OutSkyCount)
{
    // The brightest sun and the brightest sky
    bool bFound = false;
    float BrightestSun = -1.0f;
    float BrightestSky = -1.0f;
    OutSunCount = 0;
    OutSkyCount = 0;
    World.Each<FDirectionalLightComponent, FTransformComponent>(
        [&View, &BrightestSun, &bFound, &OutSunCount](
            MEntity Entity, const FDirectionalLightComponent& Light, const FTransformComponent& Transform)
        {
            if (Entity.IsActive() && Light.Illuminance > 0.0f)
            {
                ++OutSunCount;
            }
            if (Entity.IsActive() && Light.Illuminance > BrightestSun)
            {
                BrightestSun = Light.Illuminance;
                bFound = true;
                View.SunDirection = Transform.World.Rotation.RotateVector(FVector::Forward());
                View.SunLight = FLinearColor::FromColor(Light.Color) * Light.Illuminance;
                View.bSunShadows = Light.bCastShadows && Light.Illuminance > 0.0f;
                View.Shadows = Light.Shadows;
            }
        });
    World.Each<FSkyLightComponent>(
        [&View, &BrightestSky, &bFound, &OutSkyCount](MEntity Entity, const FSkyLightComponent& Light)
        {
            if (!Entity.IsActive())
            {
                return;
            }
            ++OutSkyCount;
            if (Light.Luminance > BrightestSky)
            {
                BrightestSky = Light.Luminance;
                bFound = true;
                View.SkyLight = FLinearColor::FromColor(Light.Color) * Light.Luminance;
                View.GroundAlbedo = FLinearColor::FromColor(Light.GroundColor);
            }
        });
    return bFound;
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
    // Without a range, a light ends where it falls to 1 lux: at the square root of its candela, in meters
    static constexpr float CentimetersPerMeter = 100.0f;
    const FLinearColor Intensity{Color.R * Candela, Color.G * Candela, Color.B * Candela, 1.0f};
    const float Brightest = FMath::Max(Intensity.R, FMath::Max(Intensity.G, Intensity.B));
    FRenderLight Light{.Position = Position,
        .Direction = Direction,
        .Intensity = Intensity,
        .Range = Range > 0.0f ? Range : CentimetersPerMeter * FMath::Sqrt(FMath::Max(Brightest, 0.0f))};

    // An outer cone of 180 degrees shines all around. A spot's cone is at most a half ball, its
    // inner cone lies inside the outer one, and it fades over at least a small step between them
    static constexpr float SmallestFade = 1.0e-4f;
    if (OuterConeAngle < 180.0f)
    {
        const float Outer = FMath::Clamp(OuterConeAngle, 0.0f, 90.0f);
        Light.CosInner = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(InnerConeAngle, 0.0f, Outer)));
        Light.CosOuter = FMath::Min(FMath::Cos(FMath::DegreesToRadians(Outer)), Light.CosInner - SmallestFade);
    }
    return Light;
}
