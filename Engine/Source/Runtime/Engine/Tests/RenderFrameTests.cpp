#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Meshes/MeshesTypes.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "Rendering/Library/FLightDebug.h"
#include "World/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// Builds the worlds the render frame tests look at
class FRenderFrameTestLibrary final
{
public: // Functions
    FRenderFrameTestLibrary() = delete;

    /** Adds a camera with Projection to World, at the origin */
    static void AddCamera(MWorld& World, ECameraProjection Projection)
    {
        const MEntity Camera = World.CreateEntity("Camera");
        Camera.Add<FTransformComponent>();
        Camera.Add<FCameraComponent>({.Projection = Projection});
    }

    /** Adds an active sun of Illuminance lux to World */
    static void AddSun(MWorld& World, float Illuminance)
    {
        const MEntity Sun = World.CreateEntity("Sun");
        Sun.Add<FTransformComponent>();
        Sun.Add<FDirectionalLightComponent>({.Illuminance = Illuminance});
    }
};

TEST_CASE("A camera with perspective shows a 3D scene before any mesh is placed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Frame.Meshes.IsEmpty());
    CHECK(Frame.bScene);
}

TEST_CASE("A flat 2D frame with no meshes and no lights draws no 3D scene")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Orthographic);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK_FALSE(Frame.bScene);
    CHECK_FALSE(Frame.bSeveralSuns);
}

TEST_CASE("A flat 2D frame draws a 3D scene for a gameplay 3D line or point, with its size and on-top choice")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Orthographic);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    Debug.SetShown("ai.paths", true);
    World->RefreshTransforms();
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, &Debug).bScene);

    Debug.Point3D("ai.paths", {0.0f, 0.0f, 100.0f}, 0.0f, 9.0f, true);
    const FRenderFrame WithPoint = FRenderFrames::Build(*World, 1.0f, &Debug);
    CHECK(WithPoint.bScene);
    REQUIRE(WithPoint.DebugShapes.Num() == 1);
    CHECK(WithPoint.DebugShapes[0].Kind == EDebugShape::Point3D);
    CHECK(WithPoint.DebugShapes[0].Thickness == doctest::Approx(9.0f));
    CHECK(WithPoint.DebugShapes[0].bOnTop);

    // The next step forgets the point; a line alone starts the scene too, tested against depth by default
    World->FixedUpdate(1.0f / 60.0f);
    Debug.Line3D("ai.paths", FVector::Zero(), {100.0f, 0.0f, 0.0f});
    const FRenderFrame WithLine = FRenderFrames::Build(*World, 1.0f, &Debug);
    CHECK(WithLine.bScene);
    REQUIRE(WithLine.DebugShapes.Num() == 1);
    CHECK(WithLine.DebugShapes[0].Kind == EDebugShape::Line3D);
    CHECK_FALSE(WithLine.DebugShapes[0].bOnTop);
}

TEST_CASE("Two shining directional lights are reported as several suns; one is not")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    FRenderFrameTestLibrary::AddSun(*World, 100000.0f);
    World->RefreshTransforms();
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, nullptr).bSeveralSuns);

    FRenderFrameTestLibrary::AddSun(*World, 0.3f);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Frame.bSeveralSuns);
    CHECK(Frame.Scene.SunLight.R == doctest::Approx(100000.0f));
}

TEST_CASE("Of two active sky lights the brightest lights the frame, with its ground, and several skies are reported")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FRenderFrameTestLibrary::AddCamera(*World, ECameraProjection::Perspective);
    const MEntity Day = World->CreateEntity("Day");
    Day.Add<FSkyLightComponent>({.Luminance = 5000.0f, .Color = FColor::White(), .GroundColor = FColor::FromHex(0xFFFFFF)});
    World->RefreshTransforms();
    const FRenderFrame One = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK_FALSE(One.bSeveralSkies);
    CHECK(One.Scene.SkyLight.G == doctest::Approx(5000.0f));
    CHECK(One.Scene.GroundAlbedo.G == doctest::Approx(1.0f));

    const MEntity Night = World->CreateEntity("Night");
    Night.Add<FSkyLightComponent>({.Luminance = 0.001f, .Color = FColor::White(), .GroundColor = FColor::FromHex(0x000000)});
    World->RefreshTransforms();
    const FRenderFrame Two = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Two.bSeveralSkies);
    CHECK(Two.Scene.SkyLight.G == doctest::Approx(5000.0f));
    CHECK(Two.Scene.GroundAlbedo.G == doctest::Approx(1.0f));
}

TEST_CASE("A frame takes the camera's exposure and the sun's shadow settings whole, as scene files write them")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    FCameraComponent Lens{.Projection = ECameraProjection::Perspective};
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FCameraComponent>(), &Lens, "Exposure.bAutomatic = false\nExposure.ExposureValue = 7.0\nExposure.Tonemapper = \"PbrNeutral\"\n").IsOk());
    Camera.Add<FCameraComponent>(Lens);
    const MEntity Sun = World->CreateEntity("Sun");
    Sun.Add<FTransformComponent>();
    FDirectionalLightComponent Light;
    REQUIRE(FPropertyText::Read(FReflection::GetStruct<FDirectionalLightComponent>(), &Light, "Shadows.Distance = 150000.0\nShadows.CascadeCount = 2\n").IsOk());
    Sun.Add<FDirectionalLightComponent>(Light);
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK_FALSE(Frame.Scene.Exposure.bAutomatic);
    CHECK(Frame.Scene.Exposure.ExposureValue == doctest::Approx(7.0f));
    CHECK(Frame.Scene.Exposure.Tonemapper == ETonemapper::PbrNeutral);
    CHECK(Frame.Scene.Shadows.Distance == doctest::Approx(150000.0f));
    CHECK(Frame.Scene.Shadows.CascadeCount == 2);
    CHECK(Frame.Scene.Shadows.DepthBias == doctest::Approx(FShadowSettings{}.DepthBias));
}

TEST_CASE("A frame gathers the point and spot lights of active entities, each spot along its entity's forward axis")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Bulb = World->CreateEntity("Bulb");
    FTransform Above;
    Above.Location = {0.0f, 0.0f, 300.0f};
    Bulb.Add<FTransformComponent>({.Local = Above});
    Bulb.Add<FPointLightComponent>({.Intensity = 100.0f, .Color = FColor::White(), .Range = 0.0f});
    const MEntity Torch = World->CreateEntity("Torch");
    FTransform Turned;
    Turned.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(90.0f));
    Torch.Add<FTransformComponent>({.Local = Turned});
    Torch.Add<FSpotLightComponent>({.Intensity = 500.0f, .Color = FColor::White(), .Range = 2000.0f, .InnerConeAngle = 20.0f, .OuterConeAngle = 30.0f});
    const MEntity Off = World->CreateEntity("Off");
    Off.Add<FTransformComponent>();
    Off.Add<FPointLightComponent>();
    Off.SetActive(false);
    const MEntity Dark = World->CreateEntity("Dark");
    Dark.Add<FTransformComponent>();
    Dark.Add<FPointLightComponent>({.Intensity = 0.0f});
    World->RefreshTransforms();

    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    REQUIRE(Frame.Lights.Num() == 2);
    const FRenderLight& Point = Frame.Lights[0];
    CHECK(Point.Position.Equals({0.0f, 0.0f, 300.0f}, 0.001f));
    CHECK(Point.Intensity.G == doctest::Approx(100.0f));
    CHECK(Point.Range == doctest::Approx(1000.0f));
    CHECK(Point.CosOuter < -1.0f);
    const FRenderLight& Spot = Frame.Lights[1];
    CHECK(Spot.Direction.Equals(FVector::Right(), 0.001f));
    CHECK(Spot.Range == doctest::Approx(2000.0f));
    CHECK(Spot.CosInner == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(20.0f))));
    CHECK(Spot.CosOuter == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(30.0f))));

    // A filter leaves out the lights of the entities it turns down, as the editor does for hidden ones
    TArray<FRenderLight> Shown;
    FRenderFrames::AddLocalLights(*World, 1.0f, Shown, [Torch](MEntity Entity) { return Entity != Torch; });
    REQUIRE(Shown.Num() == 1);
    CHECK(Shown[0].CosOuter < -1.0f);
}

TEST_CASE("A frame draws the reach of its lights only while the Light Ranges category is shown")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MDebugDraw Debug;
    FLightDebug::AddCategories(Debug);
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, &Debug).bLightRanges);
    Debug.SetShown(FLightDebug::RangesCategory, true);
    CHECK(FRenderFrames::Build(*World, 1.0f, &Debug).bLightRanges);
}

TEST_CASE("The lamps inside a mesh follow its transform at their own brightness, and none shine at an emissive scale of 0")
{
    const FMeshLight Lamps[] = {
        {.Position = {100.0f, 0.0f, 0.0f}, .Direction = FVector::Forward(), .Color = {1.0f, 0.5f, 0.25f, 1.0f}, .Intensity = 200.0f, .Range = 500.0f, .InnerConeAngle = 10.0f, .OuterConeAngle = 20.0f},
        {.Intensity = 50.0f},
    };
    FRenderMesh Mesh{.Transform = {.Location = {0.0f, 0.0f, 1000.0f}, .Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(90.0f)), .Scale = {2.0f, 2.0f, 2.0f}}, .EmissiveScale = 3.0f};
    TArray<FRenderLight> Lights;
    FRenderFrames::AddMeshLights(Lamps, Mesh, Lights);
    REQUIRE(Lights.Num() == 2);
    CHECK(Lights[0].Position.Equals({0.0f, 200.0f, 1000.0f}, 0.01f));
    CHECK(Lights[0].Direction.Equals(FVector::Right(), 0.001f));
    CHECK(Lights[0].Intensity.R == doctest::Approx(200.0f));
    CHECK(Lights[0].Intensity.B == doctest::Approx(50.0f));
    CHECK(Lights[0].Range == doctest::Approx(500.0f));
    CHECK(Lights[0].CosOuter == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(20.0f))));
    CHECK(Lights[1].Intensity.G == doctest::Approx(50.0f));
    CHECK(Lights[1].CosOuter < -1.0f);

    Mesh.EmissiveScale = 0.0f;
    Lights.SetNum(0);
    FRenderFrames::AddMeshLights(Lamps, Mesh, Lights);
    CHECK(Lights.IsEmpty());
}

TEST_CASE("A light's range is resolved once, and its cone always fades from inside out: inner past outer, a cone of 0 and a cone past a half ball are kept in bounds")
{
    const FMeshLight Lamps[] = {
        {.Intensity = 400.0f, .Range = 0.0f, .InnerConeAngle = 40.0f, .OuterConeAngle = 30.0f},
        {.Intensity = 400.0f, .Range = 250.0f, .InnerConeAngle = 0.0f, .OuterConeAngle = 0.0f},
        {.Intensity = 400.0f, .Range = 250.0f, .InnerConeAngle = 100.0f, .OuterConeAngle = 120.0f},
        {.Intensity = 400.0f, .Range = 250.0f, .InnerConeAngle = 0.0f, .OuterConeAngle = 180.0f},
    };
    TArray<FRenderLight> Lights;
    FRenderFrames::AddMeshLights(Lamps, FRenderMesh{}, Lights);
    REQUIRE(Lights.Num() == 4);
    CHECK(Lights[0].Range == doctest::Approx(2000.0f));
    CHECK(Lights[1].Range == doctest::Approx(250.0f));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        CAPTURE(Index);
        CHECK_FALSE(std::isnan(Lights[Index].CosInner));
        CHECK_FALSE(std::isnan(Lights[Index].CosOuter));
        CHECK(Lights[Index].CosOuter >= -1.0f);
        CHECK(Lights[Index].CosInner >= Lights[Index].CosOuter + 0.9e-4f);
    }
    CHECK(Lights[0].CosInner == doctest::Approx(FMath::Cos(FMath::DegreesToRadians(30.0f))));
    CHECK(Lights[1].CosInner == doctest::Approx(1.0f));
    CHECK(Lights[2].CosInner == doctest::Approx(0.0f));
    CHECK(Lights[3].CosOuter < -1.0f);
}
