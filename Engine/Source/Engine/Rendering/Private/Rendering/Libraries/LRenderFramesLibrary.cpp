#include "Rendering/Libraries/LRenderFramesLibrary.h"

#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSpotLightComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneValuesLibrary.h"
#include "World/Sprites/Components/CSpritePoseComponent.h"
#include "World/Sprites/Libraries/LSpriteOrdersLibrary.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"

FRenderFrame LRenderFramesLibrary::Build(
    MWorld& World, float Alpha, const SDebugDrawSubsystem* Debug, const MRenderViewRegistry* Views, const MPostProcessRegistry* PostProcesses)
{
    FRenderFrame Frame;
    Frame.Alpha = Alpha;
    Frame.Scene.Look = Debug != nullptr && Views != nullptr ? Views->FindMode(Debug->GetMode()).Look : FViewLook();
    Frame.Plane = FScenePlane::Of(World);
    AddCamera(World, Alpha, Frame);
    if (Frame.Camera.bValid)
    {
        World.GetViews().Add(Frame.Scene.GetWorldView());
    }
    Frame.Found = AddLights(World, Frame.Scene);
    AddLocalLights(World, Alpha, Frame.Lights);

    // A view mode shows the scene's own colors, which a post process would change
    if (PostProcesses != nullptr && Frame.Scene.Look.IsPicture() && Frame.Camera.bValid)
    {
        AddPostProcesses(World, World.FindViewCamera(), *PostProcesses, Frame.Scene);
        if (Frame.Plane.bFlat)
        {
            Frame.FlatPostProcesses = MoveTemp(Frame.Scene.PostProcesses);
            Frame.Scene.PostProcesses = TArray<FPostProcessRun>();
        }
    }

    AddSprites(World, Frame.Plane, Alpha, Frame.Sprites);
    AddDebugViews(Debug, World, Alpha, Frame);
    Frame.bFlatEffects = Frame.Plane.bFlat && !Frame.Scene.IsPerspective();

    // A perspective camera shows a 3D scene even when it is empty
    Frame.bScene = Frame.bScene || World.HasAny<CStaticMeshComponent>()
        || (Frame.Camera.bValid && Frame.Scene.IsPerspective());
    AddFlatFog(Frame);
    return Frame;
}

void LRenderFramesLibrary::AddFlatFog(FRenderFrame& Frame)
{
    Frame.FlatFog = FFlatFog::Find(Frame.Scene, Frame.Plane);
    if (!Frame.FlatFog.IsSet())
    {
        return;
    }
    const FFlatFog& Fog = Frame.FlatFog.GetValue();
    for (FRenderSprite& Sprite : Frame.Sprites)
    {
        Sprite.Fog = Fog.GetThickness(Sprite.Depth);
    }
    for (FRenderTiles& Tiles : Frame.Scene.Tiles)
    {
        Tiles.Fog = Fog.GetThickness(Frame.Plane.GetDepth(Tiles.Origin));
    }
    for (FRenderFlatWater& Water : Frame.Scene.Waters)
    {
        Water.Fog = Fog.GetThickness(Frame.Plane.GetDepth(Water.Place.Location));
    }
    for (FRenderParticles& Particles : Frame.Scene.Particles)
    {
        Particles.Fog = Fog.GetThickness(Frame.Plane.GetDepth(Particles.Place));
    }
}

void LRenderFramesLibrary::AddPostProcesses(MWorld& World, FEntity Camera, const MPostProcessRegistry& PostProcesses, FSceneView& View)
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

void LRenderFramesLibrary::AddSprites(
    MWorld& World, const FScenePlane& Plane, float Alpha, TArray<FRenderSprite>& OutSprites)
{
    const bool bByHeight = LSpriteOrdersLibrary::IsByHeight(World);
    SSpriteSheetsSubsystem* const Sheets = World.FindSubsystem<SSpriteSheetsSubsystem>();
    const auto FindShape = [Sheets](const CSpriteComponent& Sprite, const FTransform& Place)
    {
        return Sheets != nullptr ? Sheets->FindShape(Sprite, Place.Scale) : SSpriteSheetsSubsystem::MakeShape(Sprite, Place.Scale, nullptr, 1.0f);
    };

    // The plane counts up where pictures count down
    const auto FindCenter = [&Plane](const FSpriteShape& Shape, const FTransform& Place)
    {
        const FVector2 Right = FVector2::FromAngle(Plane.ToPlaneAngle(Place.Rotation));
        return Plane.ToPlane(Place.Location) + Right * Shape.Middle.X + FVector2(Right.Y, -Right.X) * Shape.Middle.Y;
    };
    const bool bPoses = World.HasAny<CSpritePoseComponent>();
    TArray<FSortedSprite> Sorted;
    World.Each<CSpriteComponent, CTransformComponent>(
        [&Sorted, &FindShape, &FindCenter, &Plane, Alpha, bByHeight, bPoses](FEntity Entity, const CSpriteComponent& Sprite, const CTransformComponent& Transform)
    {
        if (!Sprite.bVisible || !Sprite.Texture.IsValid() || !Entity.IsActive())
        {
            return;
        }
        // The texture's width lies along the axis whose direction the plane's angle measures
        const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
        FSortedSprite Entry;
        Entry.Sprite.Texture = Sprite.Texture;
        Entry.Sprite.Angle = Plane.ToPlaneAngle(Blended.Rotation);
        Entry.Sprite.Tint = Sprite.Tint;
        Entry.Sprite.Depth = Plane.GetDepth(Blended.Location);
        Entry.Sprite.bLit = Sprite.bLit;
        const FSpriteShape Shape = FindShape(Sprite, Blended);
        Entry.Sprite.Center = FindCenter(Shape, Blended);
        Entry.Sprite.Size = Shape.Size;
        if (Shape.Piece != nullptr)
        {
            Entry.Sprite.RegionPosition = Shape.Piece->Position;
            Entry.Sprite.RegionSize = Shape.Piece->Size;
        }
        const CSpritePoseComponent* const Posed = bPoses ? Entity.FindComponent<CSpritePoseComponent>() : nullptr;
        Entry.Sprite.Pose = Posed != nullptr ? Posed->Pose : nullptr;
        Entry.Order = LSpriteOrdersLibrary::Make(Entity, Sprite);
        if (bByHeight)
        {
            const FEntity Lead = Entry.Order.Lead;
            const CTransformComponent* const Place = Lead != Entity ? Lead.FindComponent<CTransformComponent>() : nullptr;
            const FTransform LeadPlace = Place != nullptr ? FTransform::Blend(Place->PreviousWorld, Place->World, Alpha) : Blended;
            Entry.Order.Height = Place != nullptr ? FindCenter(FindShape(Lead.GetComponent<CSpriteComponent>(), LeadPlace), LeadPlace).Y : Entry.Sprite.Center.Y;
        }
        Sorted.Add(Entry);
    });
    Sorted.Sort([](const FSortedSprite& Left, const FSortedSprite& Right)
    {
        return LSpriteOrdersLibrary::IsDrawnBefore(Left.Order, Right.Order);
    });
    OutSprites.Reserve(Sorted.Num());
    for (const FSortedSprite& Entry : Sorted)
    {
        OutSprites.Emplace(Entry.Sprite).DrawOrder = Entry.Order.DrawOrder;
    }
}

void LRenderFramesLibrary::AddDebugViews(const SDebugDrawSubsystem* Debug, MWorld& World, float Alpha, FRenderFrame& Frame)
{
    if (Debug == nullptr)
    {
        return;
    }
    Frame.bLightRanges = Debug->IsShown(LRenderViewsLibrary::RangesCategory);
    Frame.bPartBoxes = Debug->IsShown(LRenderViewsLibrary::PartsCategory);
    Frame.WindView = LRenderViewsLibrary::GetWindView(Debug);
    if constexpr (ENGINE_BUILD_SHIPPING)
    {
        // Shipping draws no debug shapes, so it never asks the subsystems for theirs
        return;
    }

    // The subsystems' shapes first, so the ones gameplay asked for draw on top
    World.AddDebugShapes(*Debug, Alpha, Frame.DebugShapes);
    for (const FDebugShape& Shape : Debug->GetShapes())
    {
        Frame.DebugShapes.Add(Shape);
    }
    Frame.bScene = Frame.bScene || Frame.DebugShapes.ContainsByPredicate([](const FDebugShape& Shape)
    {
        return Shape.Type == EDebugShape::Line3D || Shape.Type == EDebugShape::Arrow3D || Shape.Type == EDebugShape::Point3D;
    });
}

void LRenderFramesLibrary::AddCamera(MWorld& World, float Alpha, FRenderFrame& Frame)
{
    // The active camera with the highest priority
    const FEntity ViewCamera = World.FindViewCamera();
    if (!ViewCamera.IsValid())
    {
        return;
    }
    const CCameraComponent& Camera = ViewCamera.GetComponent<CCameraComponent>();
    const CTransformComponent& Transform = ViewCamera.GetComponent<CTransformComponent>();
    const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
    Frame.Camera.bValid = true;
    Frame.Camera.Center = Frame.Plane.ToPlane(Blended.Location);
    Frame.Camera.ViewSize = LMathLibrary::Max(Camera.ViewSize, 1.0f);
    FSceneView& View = Frame.Scene;
    View.Eye = Blended.Location;
    View.Rotation = Blended.Rotation;
    View.Projection = Camera.Projection;
    View.FieldOfView = Camera.FieldOfView;
    View.ViewSize = LMathLibrary::Max(Camera.ViewSize, 1.0f);
    View.NearClip = Camera.NearClip;
    static constexpr double Around = static_cast<double>(FSceneView::TimeAround);
    View.Time = static_cast<float>(World.GetTime() - LMathLibrary::Floor(World.GetTime() / Around) * Around);
    View.Exposure = Camera.Exposure;
    View.BloomIntensity = Camera.BloomIntensity;
}

TOptional<FCameraView> LRenderFramesLibrary::GetCameraView(const FRenderFrame& Frame, FVector2 PictureSize)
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
    const float HalfAngle = LMathLibrary::DegreesToRadians(Scene.FieldOfView) * 0.5f;
    const float FocalPerHeight = 0.5f * LMathLibrary::Cos(HalfAngle) / LMathLibrary::Sin(HalfAngle);
    return FCameraView::Perspective(Scene.Eye, Scene.Rotation.RotateVector(FVector::Forward()),
        Scene.Rotation.RotateVector(FVector::Right()), Scene.Rotation.RotateVector(FVector::Up()), FocalPerHeight);
}

FCameraView LRenderFramesLibrary::GetPlaneView(const FRenderFrame& Frame, FVector2 PictureSize)
{
    return FCameraView::FacingPlane(
        Frame.Plane, Frame.Camera.Center, LMathLibrary::Min(PictureSize.X, PictureSize.Y) / Frame.Camera.ViewSize);
}

FFoundLights LRenderFramesLibrary::AddLights(MWorld& World, FSceneView& View)
{
    // The brightest sun and the brightest sky
    FFoundLights Found;
    float BrightestSun = -1.0f;
    float BrightestSky = -1.0f;
    World.Each<CDirectionalLightComponent, CTransformComponent>(
        [&View, &BrightestSun, &Found](
            FEntity Entity, const CDirectionalLightComponent& Light, const CTransformComponent& Transform)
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
    World.Each<CSkyLightComponent>(
        [&View, &BrightestSky, &Found](FEntity Entity, const CSkyLightComponent& Light)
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
    View.Values = LSceneValuesLibrary::GetAll(World);
    Found.bAny = Found.bAny || View.Sky.IsSet();
    return Found;
}

void LRenderFramesLibrary::AddLocalLights(
    MWorld& World, float Alpha, TArray<FRenderLight>& OutLights, const TFunction<bool(FEntity)>& IsShown)
{
    World.Each<CPointLightComponent, CTransformComponent>(
        [&OutLights, &IsShown, Alpha](
            FEntity Entity, const CPointLightComponent& Light, const CTransformComponent& Transform)
    {
        if (Entity.IsActive() && Light.Intensity > 0.0f && (!IsShown.IsSet() || IsShown(Entity)))
        {
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            OutLights.Emplace(MakeLight(Blended.Location, FVector::Forward(), FLinearColor::FromColor(Light.Color),
                Light.Intensity, Light.Range, 0.0f, 180.0f)).Flat = Light.Flat;
        }
    });
    World.Each<CSpotLightComponent, CTransformComponent>(
        [&OutLights, &IsShown, Alpha](
            FEntity Entity, const CSpotLightComponent& Light, const CTransformComponent& Transform)
    {
        if (Entity.IsActive() && Light.Intensity > 0.0f && (!IsShown.IsSet() || IsShown(Entity)))
        {
            const FTransform Blended = FTransform::Blend(Transform.PreviousWorld, Transform.World, Alpha);
            const FVector Axis = Blended.Rotation.RotateVector(FVector::Forward());
            OutLights.Emplace(MakeLight(Blended.Location, Axis, FLinearColor::FromColor(Light.Color), Light.Intensity,
                Light.Range, Light.InnerConeAngle, Light.OuterConeAngle)).Flat = Light.Flat;
        }
    });
}

void LRenderFramesLibrary::AddMeshLights(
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

FRenderLight LRenderFramesLibrary::MakeLight(const FVector& Position, const FVector& Direction, const FLinearColor& Color,
    float Candela, float Range, float InnerConeAngle, float OuterConeAngle)
{
    // Without a range, a light ends where it falls to 1 lux
    static constexpr float CentimetersPerMeter = 100.0f;
    const FLinearColor Intensity = FLinearColor(Color.R * Candela, Color.G * Candela, Color.B * Candela, 1.0f);
    const float Brightest = LMathLibrary::Max(Intensity.R, LMathLibrary::Max(Intensity.G, Intensity.B));
    FRenderLight Light;
    Light.Position = Position;
    Light.Direction = Direction;
    Light.Intensity = Intensity;
    Light.Range = Range > 0.0f ? Range : CentimetersPerMeter * LMathLibrary::Sqrt(LMathLibrary::Max(Brightest, 0.0f));

    // An outer cone of 180 degrees shines all around; fades need at least a small step
    static constexpr float SmallestFade = 1.0e-4f;
    if (OuterConeAngle < 180.0f)
    {
        const float Outer = LMathLibrary::Clamp(OuterConeAngle, 0.0f, 90.0f);
        Light.CosInner = LMathLibrary::Cos(LMathLibrary::DegreesToRadians(LMathLibrary::Clamp(InnerConeAngle, 0.0f, Outer)));
        Light.CosOuter = LMathLibrary::Min(LMathLibrary::Cos(LMathLibrary::DegreesToRadians(Outer)), Light.CosInner - SmallestFade);
    }
    return Light;
}
