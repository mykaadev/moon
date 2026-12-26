#include "Rendering/Libraries/LAntiAliasingLibrary.h"
#include "Rendering/Libraries/LPostProcessScenesLibrary.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

#include <cstring>
#include <doctest/doctest.h>

// What the test passes read: a strength and a step count, laid out as a shader would
struct FPostTestParameters final
{
    float Strength = 0.0f;
    uint32 Steps = 0;
};

// A pass named Name, run at Order with Strength, or skipped when Strength is 0
static FPostProcessDesc MakePass(FName Name, int32 Order, float Strength)
{
    FPostProcessDesc Desc;
    Desc.Name = Name;
    Desc.Shader = "Test";
    Desc.Order = Order;
    Desc.Gather = [Strength](MWorld&, FEntity Camera, FPostProcessParameters& Out)
    {
        if (Strength == 0.0f || !Camera.IsValid())
        {
            return false;
        }
        FPostTestParameters Parameters;
        Parameters.Strength = Strength;
        Parameters.Steps = 4;
        Out.Set(Parameters);
        return true;
    };
    return Desc;
}

// The parameters Run carries
static FPostTestParameters ReadParameters(const FPostProcessRun& Run)
{
    FPostTestParameters Parameters;
    std::memcpy(&Parameters, Run.Parameters.Bytes, sizeof(Parameters));
    return Parameters;
}

// A world with an active perspective camera
static FEntity MakeCamera(MWorld& World)
{
    const FEntity Camera = World.CreateEntity("Camera");
    Camera.AddComponent<CTransformComponent>();
    Camera.AddComponent<CCameraComponent>().Projection = ECameraProjection::Perspective;
    return Camera;
}

// Where the depth Depth at Place, from 0 to 1 over the depth image, is from the eye: what ReadPositionFromEye does
static FVector GetPositionFromEye(const FPostProcessScene& Scene, FVector2 Place, float Depth)
{
    const bool bFlat = Scene.OrthographicDepth > 0.0f;
    const float Distance = bFlat ? Scene.OrthographicDepth * (1.0f - 2.0f * Depth) : Scene.NearClip / Depth;
    const FVector2 Straight = (Place - Scene.Shift) * 2.0f - FVector2(1.0f, 1.0f);
    return Scene.Forward * Distance + (Scene.Right * Straight.X - Scene.Up * Straight.Y) * (bFlat ? 1.0f : Distance);
}

// Draws Point, seen from the eye, with View into a depth image moved Pixels aside, and checks that Make's scene finds it
static void CheckFindsPoint(const FSceneView& View, const FVector& Point, FVector2 Pixels, float Allowed)
{
    const FVector2 Size = FVector2(1280.0f, 720.0f);
    const FVector Clip = LAntiAliasingLibrary::Shift(View.GetViewProjection(Size), Pixels, Size).TransformPoint(Point);
    const FVector2 Place = FVector2(Clip.X * 0.5f + 0.5f, Clip.Y * 0.5f + 0.5f);
    const FPostProcessScene Scene = LPostProcessScenesLibrary::Make(View, 7, Size, FVector2(Pixels.X / Size.X, Pixels.Y / Size.Y));
    CHECK(Scene.Depth == 7);
    CHECK(Scene.DepthSize == Size);
    CHECK(Scene.Eye == View.Eye);
    CHECK((GetPositionFromEye(Scene, Place, Clip.Z) - Point).Length() < Allowed);
}

TEST_CASE("Rendering - a post process finds what the depth image shows, moved aside or not, with and without perspective")
{
    FSceneView View;
    View.Eye = FVector(100000.0f, -60000.0f, 300.0f);
    View.Rotation = FQuat::FromAxisAngle(FVector::Up(), 0.4f) * FQuat::FromAxisAngle(FVector::Right(), 0.25f);
    View.FieldOfView = 70.0f;
    View.NearClip = 5.0f;
    View.ViewSize = 900.0f;
    for (const FVector2 Pixels : {FVector2(), FVector2(0.375f, -0.4375f)})
    {
        for (const FVector& Aside : {FVector(300.0f, 0.0f, 0.0f), FVector(800.0f, 350.0f, -200.0f), FVector(2000.0f, -420.0f, 380.0f)})
        {
            const FVector Point = View.Rotation.RotateVector(Aside);
            View.Projection = ECameraProjection::Perspective;
            CheckFindsPoint(View, Point, Pixels, 0.05f);

            // Without perspective, depth spans twenty kilometers, so a step of it is about a millimeter
            View.Projection = ECameraProjection::Orthographic;
            CheckFindsPoint(View, Point, Pixels, 0.2f);
        }
    }
}

TEST_CASE("Rendering - a post process does not read depth unless it asks")
{
    CHECK_FALSE(FPostProcessDesc().bReadsDepth);
}

TEST_CASE("Rendering - post processes run by order, then as they registered, and Gather may skip one")
{
    MPostProcessRegistry PostProcesses;
    PostProcesses.Register(MakePass("Late", 10, 1.0f));
    PostProcesses.Register(MakePass("Skipped", 0, 0.0f));
    PostProcesses.Register(MakePass("Early", -5, 2.0f));
    PostProcesses.Register(MakePass("AlsoLate", 10, 3.0f));
    TUniquePtr<MWorld> World = MWorld::Create();
    const FEntity Camera = MakeCamera(*World);

    FSceneView View;
    LRenderFramesLibrary::AddPostProcesses(*World, Camera, PostProcesses, View);
    REQUIRE(View.PostProcesses.Num() == 3);
    CHECK(View.PostProcesses[0].Pass == 2);
    CHECK(View.PostProcesses[1].Pass == 0);
    CHECK(View.PostProcesses[2].Pass == 3);
    CHECK(ReadParameters(View.PostProcesses[0]).Strength == 2.0f);
    CHECK(ReadParameters(View.PostProcesses[2]).Strength == 3.0f);
    CHECK(ReadParameters(View.PostProcesses[2]).Steps == 4);

    // The bytes past what Set copied stay zero
    for (int32 Index = static_cast<int32>(sizeof(FPostTestParameters)); Index < FPostProcessParameters::MaxBytes; ++Index)
    {
        CHECK(View.PostProcesses[0].Parameters.Bytes[Index] == 0);
    }
}

TEST_CASE("Rendering - a frame gathers post processes for its camera, and none without one")
{
    MPostProcessRegistry PostProcesses;
    PostProcesses.Register(MakePass("Only", 0, 1.0f));
    TUniquePtr<MWorld> World = MWorld::Create();
    CHECK(LRenderFramesLibrary::Build(*World, 1.0f, nullptr, nullptr, &PostProcesses).Scene.PostProcesses.IsEmpty());

    static_cast<void>(MakeCamera(*World));
    const FRenderFrame Frame = LRenderFramesLibrary::Build(*World, 1.0f, nullptr, nullptr, &PostProcesses);
    REQUIRE(Frame.Scene.PostProcesses.Num() == 1);
    CHECK(Frame.Scene.PostProcesses[0].Pass == 0);
    CHECK(LRenderFramesLibrary::Build(*World, 1.0f, nullptr, nullptr).Scene.PostProcesses.IsEmpty());
}
