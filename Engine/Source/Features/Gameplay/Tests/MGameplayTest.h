#pragma once

#include "Core/Math/Types/FRotator.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Input/Libraries/LInputActionFileLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

// A world with 3D physics and the pull of the Earth, stepped as the application steps a game
class MGameplayTest final
{
public: // Functions
    /** Constructor */
    explicit MGameplayTest(int32 InStepsPerSecond = 60, float Gravity = 980.0f)
        : StepsPerSecond(InStepsPerSecond),
          Input(Session.AddSubsystem<SInputSubsystem>(EFramePhase::BeginFrame)),
          World(MWorld::Create(nullptr, EWorldType::Game, &Session)),
          Physics(World->AddSubsystem<SPhysics3DSubsystem>(ETickGroup::Physics))
    {
        const FEntity Settings = World->CreateEntity("World Settings");
        Settings.AddComponent<CSceneSettingsComponent>();
        Settings.AddComponent<FPhysics3DSettings>().Gravity = FVector(0.0f, 0.0f, -Gravity);
        const TResult<FInputActionSet> Actions = LInputActionFileLibrary::Parse(ActionsFile, "Test.input");
        REQUIRE(Actions.IsOk());
        REQUIRE(Input.AddActions(Actions.GetValue()).IsOk());
    }

    /** An entity at Location, in centimeters */
    [[nodiscard]] FEntity Make(FStringView Name, const FVector& Location) const
    {
        const FEntity Entity = World->CreateEntity(Name);
        Entity.AddComponent<CTransformComponent>().Local.Location = Location;
        return Entity;
    }

    /** A box of Size, in centimeters, around Location; Static when nothing moves it */
    FEntity MakeBox(const FVector& Location, const FVector& Size, EBody3DType Type = EBody3DType::Static) const
    {
        const FEntity Box = Make("Box", Location);
        CCollider3DComponent& Collider = Box.AddComponent<CCollider3DComponent>();
        Collider.Shape = ECollider3DShape::Box;
        Collider.Size = Size;
        Collider.Density = 100.0f;
        if (Type != EBody3DType::Static)
        {
            Box.AddComponent<CBody3DComponent>().Type = Type;
        }
        return Box;
    }

    /** A wide floor whose top is at 0 */
    FEntity MakeGround() const { return MakeBox(FVector(0.0f, 0.0f, -50.0f), FVector(10000.0f, 10000.0f, 100.0f)); }

    /** A character 180 cm tall with its feet at Feet, as the editor places one */
    BCharacterBehavior& MakeCharacter(const FVector& Feet) const
    {
        const FEntity Entity = Make("Player", Feet);
        CCollider3DComponent& Capsule = Entity.AddComponent<CCollider3DComponent>();
        Capsule.Shape = ECollider3DShape::Capsule;
        Capsule.Radius = 35.0f;
        Capsule.Height = 180.0f;
        Capsule.Offset = FVector(0.0f, 0.0f, 90.0f);
        CBody3DComponent& Body = Entity.AddComponent<CBody3DComponent>();
        Body.Type = EBody3DType::Kinematic;
        Body.GravityScale = 2.0f;
        return Entity.AddBehavior<BCharacterBehavior>();
    }

    /** A character with its feet at Feet that the player controls */
    BCharacterBehavior& MakePlayer(const FVector& Feet) const
    {
        BCharacterBehavior& Player = MakeCharacter(Feet);
        Player.GetEntity().AddBehavior<BPlayerControlBehavior>();
        return Player;
    }

    /** Takes a frame without a fixed step, while the keys with the platform scancodes Keys are down */
    void Frame(const TArray<uint32>& Keys, FVector2 Mouse = {}, float Blend = 1.0f) const
    {
        Input.BeginFrame();
        for (const uint32 Key : {KeyW, KeyD, KeySpace, KeyLeftShift})
        {
            Input.OnKeyEvent(Key, Keys.Contains(Key));
        }
        Input.OnMouseMotion(Mouse);
        Input.OnFrame(GetStepTime());
        World->Update(GetStepTime(), Blend);
    }

    /** Takes Count frames with a fixed step each, with the keys Keys down */
    void Frames(int32 Count, const TArray<uint32>& Keys) const
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Frame(Keys);
            Step();
        }
    }

    /** Takes Steps fixed steps */
    void Step(int32 Steps = 1) const
    {
        for (int32 Index = 0; Index < Steps; ++Index)
        {
            World->FixedUpdate(GetStepTime());
        }
    }

    /** Sets the properties of Behavior that Values names, one on each line, as a scene file does */
    template <typename BehaviorType>
    static void Set(BehaviorType& Behavior, FStringView Values)
    {
        REQUIRE(LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<BehaviorType>(), &Behavior, Values).IsOk());
    }

    /** How long a step is, in seconds */
    [[nodiscard]] float GetStepTime() const { return 1.0f / static_cast<float>(StepsPerSecond); }

    /** Where the entity of Behavior is in the world, in centimeters */
    [[nodiscard]] static FVector GetLocation(const BBehavior& Behavior)
    {
        return Behavior.GetEntity().ComputeWorldTransform().Location;
    }

public: // Variables
    /** The platform scancodes of keys */
    static constexpr uint32 KeyW = 26;
    static constexpr uint32 KeyD = 7;
    static constexpr uint32 KeySpace = 44;
    static constexpr uint32 KeyLeftShift = 225;

    /** The player's actions, as a new project has them */
    static constexpr FStringView ActionsFile = R"(
[Contexts.Play.Actions.Move]
Type = "Axis2D"
Bindings = [{ Input = "Keyboard.W", Axis = "Y" }, { Input = "Keyboard.D" }]
[Contexts.Play.Actions.Run]
Bindings = [{ Input = "Keyboard.LeftShift" }]
[Contexts.Play.Actions.Jump]
Bindings = [{ Input = "Keyboard.Space", Trigger = "Pressed" }]
[Contexts.Play.Actions.Look]
Type = "Delta2D"
Bindings = [{ Input = "Mouse.Motion" }]
)";
    /** How many fixed steps a second has */
    int32 StepsPerSecond = 60;

    /** The session of the world */
    MSession Session;

    /** The player's input */
    SInputSubsystem& Input;

    /** The world */
    TUniquePtr<MWorld> World;

    /** Its physics */
    SPhysics3DSubsystem& Physics;
};
