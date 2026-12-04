#include "Components/Data/Components.h"
#include "World/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// Adds a camera with Projection to World, at the origin
static void AddCamera(MWorld& World, ECameraProjection Projection)
{
    const MEntity Camera = World.CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    Camera.Add<FCameraComponent>({.Projection = Projection});
}

// Adds an active sun of Illuminance lux to World
static void AddSun(MWorld& World, float Illuminance)
{
    const MEntity Sun = World.CreateEntity("Sun");
    Sun.Add<FTransformComponent>();
    Sun.Add<FDirectionalLightComponent>({.Illuminance = Illuminance});
}

TEST_CASE("A camera with perspective shows a 3D scene before any mesh is placed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    AddCamera(*World, ECameraProjection::Perspective);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Frame.Meshes.IsEmpty());
    CHECK(Frame.bScene);
}

TEST_CASE("A flat 2D frame with no meshes and no lights draws no 3D scene")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    AddCamera(*World, ECameraProjection::Orthographic);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK_FALSE(Frame.bScene);
    CHECK_FALSE(Frame.bSeveralSuns);
}

TEST_CASE("Two shining directional lights are reported as several suns; one is not")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    AddCamera(*World, ECameraProjection::Perspective);
    AddSun(*World, 100000.0f);
    World->RefreshTransforms();
    CHECK_FALSE(FRenderFrames::Build(*World, 1.0f, nullptr).bSeveralSuns);

    AddSun(*World, 0.3f);
    World->RefreshTransforms();
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr);
    CHECK(Frame.bSeveralSuns);
    CHECK(Frame.Scene.SunLight.R == doctest::Approx(100000.0f));
}
