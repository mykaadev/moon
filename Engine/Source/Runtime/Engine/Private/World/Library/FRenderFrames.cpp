#include "World/Library/FRenderFrames.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Rendering/Library/FLightDebug.h"
#include "Scenes/Library/FScene.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

FRenderFrame FRenderFrames::Build(MWorld& World, float Alpha, const MDebugDraw* Debug)
{
    FRenderFrame Frame;
    const FScenePlane Plane = FScenePlane::Of(World);
    Frame.Plane = Plane;

    // The active camera with the highest priority
    if (const MEntity ViewCamera = World.FindViewCamera(); ViewCamera.IsValid())
    {
        const FCameraComponent& Camera = ViewCamera.Get<FCameraComponent>();
        const FTransformComponent& Transform = ViewCamera.Get<FTransformComponent>();
        {
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            Frame.Camera = {.bValid = true, .Center = Plane.ToPlane(Blended.Location), .ViewSize = FMath::Max(Camera.ViewSize, 1.0f)};
            FSceneView& View = Frame.Scene;
            View.Eye = Blended.Location;
            View.Rotation = Blended.Rotation;
            View.Projection = Camera.Projection;
            View.FieldOfView = Camera.FieldOfView;
            View.ViewSize = FMath::Max(Camera.ViewSize, 1.0f);
            View.NearClip = Camera.NearClip;
            CopyExposure(Camera, View);
        }
    }
    (void)AddLights(World, Frame.Scene);
    int32 SunCount = 0;
    World.Each<FDirectionalLightComponent>([&SunCount](MEntity Entity, const FDirectionalLightComponent& Light)
        {
        if (Entity.IsActive() && Light.Illuminance > 0.0f)
        {
            ++SunCount;
        } });
    Frame.bSeveralSuns = SunCount > 1;

    // The false-color view, while its debug category is on
    if (Debug != nullptr && Debug->IsShown(FLightDebug::ExposureCategory))
    {
        Frame.Scene.ViewMode = ESceneViewMode::ExposureFalseColor;
    }

    // The meshes
    World.Each<FStaticMeshComponent, FTransformComponent>([&Frame, Alpha](MEntity Entity, const FStaticMeshComponent& Mesh, const FTransformComponent& Transform)
        {
        if (Mesh.bVisible && Mesh.Mesh.IsValid() && Entity.IsActive())
        {
            Frame.Meshes.Add({.Mesh = Mesh.Mesh, .Transform = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha), .Tint = Mesh.Tint, .bCastShadows = Mesh.bCastShadows, .EmissiveScale = Mesh.EmissiveScale});
        } });

    // The sprites, sorted by draw order; of equal ones, as the scene's sort says, then those that
    // share a texture together, so they draw in one batch, then by entity, the same every frame
    const MEntity Settings = FScene::FindSettings(World);
    const bool bByHeight = Settings.IsValid() && Settings.Has<FSceneSettingsComponent>() && Settings.Get<FSceneSettingsComponent>().SpriteSort == ESpriteSort::DrawOrderThenHeight;
    struct FSortedSprite final
    {
        /** The sprite as it is drawn */
        FRenderSprite Sprite;

        /** Its draw order, and its entity's number */
        int32 DrawOrder = 0;
        uint32 Number = 0;
    };
    TArray<FSortedSprite> Sorted;
    World.Each<FSpriteComponent, FTransformComponent>([&Sorted, Alpha, Plane](MEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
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
            .Number = Entity.GetNumber()}); });
    Sorted.Sort([bByHeight](const FSortedSprite& Left, const FSortedSprite& Right)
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
        return Left.Number < Right.Number; });
    Frame.Sprites.Reserve(Sorted.Num());
    for (const FSortedSprite& Entry : Sorted)
    {
        Frame.Sprites.Add(Entry.Sprite);
    }

    if (Debug != nullptr)
    {
        FPhysics2DDebug::AddColliderShapes(*Debug, World, Alpha, Frame.DebugShapes);
        FPhysics3DDebug::AddColliderShapes(*Debug, World, Alpha, Frame.DebugShapes);
        for (const FDebugShape& Shape : Debug->GetShapes())
        {
            Frame.DebugShapes.Add(Shape);
        }
    }

    // A camera with perspective shows a 3D scene even before anything is in it, so its exposure and bloom keep working
    const bool bShapes3D = Frame.DebugShapes.ContainsByPredicate([](const FDebugShape& Shape)
        { return Shape.Kind == EDebugShape::Line3D || Shape.Kind == EDebugShape::Point3D; });
    Frame.bScene = !Frame.Meshes.IsEmpty() || bShapes3D || (Frame.Camera.bValid && Frame.Scene.Projection == ECameraProjection::Perspective);
    return Frame;
}

bool FRenderFrames::AddLights(MWorld& World, FSceneView& View)
{
    // The brightest sun, and the sky lights added together
    bool bFound = false;
    float BrightestSun = -1.0f;
    World.Each<FDirectionalLightComponent, FTransformComponent>([&View, &BrightestSun, &bFound](MEntity Entity, const FDirectionalLightComponent& Light, const FTransformComponent& Transform)
        {
        if (Entity.IsActive() && Light.Illuminance > BrightestSun)
        {
            BrightestSun = Light.Illuminance;
            bFound = true;
            View.SunDirection = Transform.World.Rotation.RotateVector(FVector::Forward());
            View.SunLight = FLinearColor::FromColor(Light.Color) * Light.Illuminance;
            View.bSunShadows = Light.bCastShadows && Light.Illuminance > 0.0f;
            View.ShadowDistance = Light.ShadowDistance;
            View.ShadowCascades = Light.CascadeCount;
            View.ShadowCascadeDistribution = Light.CascadeDistribution;
            View.ShadowResolution = Light.ShadowResolution;
            View.ShadowDepthBias = Light.DepthBias;
            View.ShadowNormalBias = Light.NormalBias;
        } });
    World.Each<FSkyLightComponent>([&View, &bFound](MEntity Entity, const FSkyLightComponent& Light)
        {
        if (Entity.IsActive())
        {
            const FLinearColor Added = FLinearColor::FromColor(Light.Color) * Light.Luminance;
            View.SkyLight = {View.SkyLight.R + Added.R, View.SkyLight.G + Added.G, View.SkyLight.B + Added.B, 1.0f};
            bFound = true;
        } });
    return bFound;
}

void FRenderFrames::CopyExposure(const FCameraComponent& Camera, FSceneView& View)
{
    View.bAutoExposure = Camera.bAutoExposure;
    View.ExposureValue = Camera.ExposureValue;
    View.ExposureCompensation = Camera.ExposureCompensation;
    View.MinimumExposureValue = Camera.MinimumExposureValue;
    View.MaximumExposureValue = Camera.MaximumExposureValue;
    View.AdaptationSpeed = Camera.AdaptationSpeed;
    View.Tonemapper = Camera.Tonemapper;
    View.BloomIntensity = Camera.BloomIntensity;
}
