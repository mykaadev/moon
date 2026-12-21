#include "Components/Data/Components.h"
#include "Rendering/Library/FRenderFrames.h"
#include "Rendering/MPostProcesses.h"
#include "World/MWorld.h"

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
    Desc.Gather = [Strength](MWorld&, MEntity Camera, FPostProcessParameters& Out)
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
static MEntity MakeCamera(MWorld& World)
{
    const MEntity Camera = World.CreateEntity("Camera");
    Camera.AddComponent<FTransformComponent>();
    Camera.AddComponent<FCameraComponent>().Projection = ECameraProjection::Perspective;
    return Camera;
}

TEST_CASE("Rendering - post processes run by order, then as they registered, and Gather may skip one")
{
    MPostProcesses PostProcesses;
    PostProcesses.Register(MakePass("Late", 10, 1.0f));
    PostProcesses.Register(MakePass("Skipped", 0, 0.0f));
    PostProcesses.Register(MakePass("Early", -5, 2.0f));
    PostProcesses.Register(MakePass("AlsoLate", 10, 3.0f));
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Camera = MakeCamera(*World);

    FSceneView View;
    FRenderFrames::AddPostProcesses(*World, Camera, PostProcesses, View);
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
    MPostProcesses PostProcesses;
    PostProcesses.Register(MakePass("Only", 0, 1.0f));
    TUniquePtr<MWorld> World = MWorld::Create();
    CHECK(FRenderFrames::Build(*World, 1.0f, nullptr, nullptr, &PostProcesses).Scene.PostProcesses.IsEmpty());

    static_cast<void>(MakeCamera(*World));
    const FRenderFrame Frame = FRenderFrames::Build(*World, 1.0f, nullptr, nullptr, &PostProcesses);
    REQUIRE(Frame.Scene.PostProcesses.Num() == 1);
    CHECK(Frame.Scene.PostProcesses[0].Pass == 0);
    CHECK(FRenderFrames::Build(*World, 1.0f, nullptr, nullptr).Scene.PostProcesses.IsEmpty());
}
