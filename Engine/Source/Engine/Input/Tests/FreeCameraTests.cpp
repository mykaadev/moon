#include "Components/Data/Components.h"
#include "Input/Library/FInputActionFile.h"
#include "Input/MFreeCamera.h"
#include "Input/MInput.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// The FreeCamera context with its four actions, as a game's .input file declares it
static constexpr const char* FreeCameraActions = R"(
[Contexts.FreeCamera]
Priority = 5

[Contexts.FreeCamera.Actions.FreeCameraMove]
Type = "Axis2D"
Bindings = [{ Input = "Keyboard.W", Axis = "Y" }, { Input = "Keyboard.D" }]

[Contexts.FreeCamera.Actions.FreeCameraLift]
Type = "Axis1D"
Bindings = [{ Input = "Keyboard.E" }]

[Contexts.FreeCamera.Actions.FreeCameraLook]
Type = "Axis2D"
Bindings = [{ Input = "Keyboard.Right" }, { Input = "Keyboard.Up", Axis = "Y" }]

[Contexts.FreeCamera.Actions.FreeCameraFast]
Bindings = [{ Input = "Keyboard.LeftShift" }]
)";

// Steps a world with a free camera on a camera entity
class FFreeCameraTestWorld final
{
public: // Functions
    FFreeCameraTestWorld() = delete;

    /** A camera at a place and turn that no pitch and yaw round trip keeps bit for bit, with a free camera */
    [[nodiscard]] static MEntity AddCamera(MWorld& World)
    {
        MEntity Camera = World.CreateEntity("Camera");
        FTransformComponent& Transform = Camera.Add<FTransformComponent>();
        Transform.Local.Location = {-620.0f, 0.0f, 260.0f};
        Transform.Local.Rotation = {0.0f, 0.1132032f, 0.0f, 0.9935719f};
        Camera.Add<FCameraComponent>();
        Camera.AddBehavior<MFreeCamera>();
        return Camera;
    }

    /** Runs Frames frames of one fixed step and one update each */
    static void Run(MWorld& World, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            World.FixedUpdate(1.0f / 60.0f);
            World.Update(1.0f / 60.0f);
        }
    }
};

TEST_CASE("A free camera without input leaves its camera exactly as it was, and turns its context on only while it runs")
{
    MSession Session;
    MInput& Input = Session.AddSubsystem<MInput>(EFramePhase::BeginFrame);
    const TResult<FInputActionSet> Set = FInputActionFile::Parse(FreeCameraActions, "FreeCamera.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Input.AddActions(*Set).IsOk());
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldKind::Game, &Session);
    const MEntity Camera = FFreeCameraTestWorld::AddCamera(*World);
    const FTransform Placed = Camera.Get<FTransformComponent>().Local;

    FFreeCameraTestWorld::Run(*World, 30);
    const FTransform& After = Camera.Get<FTransformComponent>().Local;
    CHECK(After.Location == Placed.Location);
    CHECK(After.Rotation == Placed.Rotation);
    CHECK(Input.IsContextActive("FreeCamera"));

    Camera.FindBehavior<MFreeCamera>()->SetEnabled(false);
    FFreeCameraTestWorld::Run(*World, 1);
    CHECK_FALSE(Input.IsContextActive("FreeCamera"));
}

TEST_CASE("A free camera whose game declares no free camera actions stays idle")
{
    // A session whose input has no actions, and a world with no input at all
    MSession Session;
    MInput& Input = Session.AddSubsystem<MInput>(EFramePhase::BeginFrame);
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldKind::Game, &Session);
    const MEntity Camera = FFreeCameraTestWorld::AddCamera(*World);
    const FTransform Placed = Camera.Get<FTransformComponent>().Local;
    FFreeCameraTestWorld::Run(*World, 5);
    CHECK(Camera.Get<FTransformComponent>().Local.Location == Placed.Location);
    CHECK_FALSE(Input.IsContextActive("FreeCamera"));

    TUniquePtr<MWorld> Alone = MWorld::Create();
    const MEntity Lonely = FFreeCameraTestWorld::AddCamera(*Alone);
    FFreeCameraTestWorld::Run(*Alone, 5);
    CHECK(Lonely.Get<FTransformComponent>().Local.Location == Placed.Location);
}

TEST_CASE("Only the viewed camera's free camera owns the context, which comes back when it is switched on again")
{
    MSession Session;
    MInput& Input = Session.AddSubsystem<MInput>(EFramePhase::BeginFrame);
    const TResult<FInputActionSet> Set = FInputActionFile::Parse(FreeCameraActions, "FreeCamera.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Input.AddActions(*Set).IsOk());
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldKind::Game, &Session);
    const MEntity Viewed = FFreeCameraTestWorld::AddCamera(*World);
    Viewed.Edit<FCameraComponent>().Priority = 1;
    const MEntity Other = FFreeCameraTestWorld::AddCamera(*World);
    FFreeCameraTestWorld::Run(*World, 2);
    REQUIRE(World->FindViewCamera() == Viewed);
    CHECK(Input.IsContextActive("FreeCamera"));

    // The camera nobody looks through leaves the context alone
    Other.FindBehavior<MFreeCamera>()->SetEnabled(false);
    FFreeCameraTestWorld::Run(*World, 1);
    CHECK(Input.IsContextActive("FreeCamera"));

    Viewed.FindBehavior<MFreeCamera>()->SetEnabled(false);
    FFreeCameraTestWorld::Run(*World, 1);
    CHECK_FALSE(Input.IsContextActive("FreeCamera"));

    Viewed.FindBehavior<MFreeCamera>()->SetEnabled(true);
    FFreeCameraTestWorld::Run(*World, 1);
    CHECK(Input.IsContextActive("FreeCamera"));
}
