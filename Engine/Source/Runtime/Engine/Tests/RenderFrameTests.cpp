#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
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
