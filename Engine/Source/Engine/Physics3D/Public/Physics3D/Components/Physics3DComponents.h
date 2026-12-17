#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "CoreMinimal.h"
#include "Physics3D/Physics3DTypes.h"
#include "Reflection/PropertyMarkers.h"
#include "World/FEntityRef.h"
#include "World/TBehaviorEvent.h"

// What happens to an entity's 3D body, for behaviors to bind to. Only a body with these
// events reports what it touches; the others touch without a word, which keeps large scenes
// cheap. Never saved
struct FBody3DEvents final
{
    /** Fires after the physics step in which the body began to touch another, or a body went into it as a sensor, or it went into a sensor */
    TBehaviorEvent<const FTouch3D&> OnTouchBegin;

    /** Fires after the physics step in which the body stopped touching Other, or left it */
    TBehaviorEvent<MEntity> OnTouchEnd;
};

// The 3D physics' settings for one scene
struct MSTRUCT(DisplayName("Physics 3D")) FPhysics3DSettings final
{
    /** What pulls every dynamic Body 3D, in centimeters per second squared: about (0, 0, -980) on Earth, (0, 0, -162) on the Moon */
    MPROPERTY(EditAnywhere,
        Tooltip("Pulls every dynamic body, in cm/s\xC2\xB2: (0, 0, -980) on Earth, (0, 0, -162) on the Moon, zero in "
                "space"))
    FVector Gravity = FVector(0.0f, 0.0f, -980.0f);

    /** The fastest any body moves, in centimeters per second. A low limit keeps piles and joints calm */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Tooltip("The fastest any body moves, in cm/s. Raise it for a rocket"))
    float MaxSpeed = 40000.0f;
};

// Makes an entity a body of the 3D physics: it moves at its velocity, and with a Collider 3D,
// it touches other bodies. The physics reads where the body is from the entity's transform,
// and writes it back after each step, with the velocities. Gameplay steers a body by setting
// its velocity, and moves it at once by setting its transform. A body under a parent moves
// in the world, and its local transform follows
struct MSTRUCT(DisplayName("Body 3D")) FBody3DComponent final
{
    /** How the body moves */
    MPROPERTY(EditAnywhere,
        Tooltip("Static never moves, Kinematic moves at its velocity and pushes others, Dynamic also falls and bounces "
                "off what it touches"))
    EBody3DType Type = EBody3DType::Dynamic;

    /** The velocity, in centimeters per second */
    MPROPERTY(EditAnywhere, Tooltip("In cm/s. Gameplay sets it to steer the body"))
    FVector Velocity;

    /** How fast the body turns about the world's X, Y and Z axes, in degrees per second */
    MPROPERTY(EditAnywhere,
        Tooltip("In degrees per second about the world's X, Y and Z axes. About Z, a positive speed turns forward "
                "toward right"))
    FVector AngularVelocity;

    /** How fast the velocity fades on its own, per second: 0 keeps it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float LinearDamping = 0.0f;

    /** How fast the turning fades on its own, per second: 0 keeps it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float AngularDamping = 0.0f;

    /** How strongly the scene's gravity pulls a dynamic body: 1 fully, 0 not at all */
    MPROPERTY(EditAnywhere)
    float GravityScale = 1.0f;

    /** True for a body that never turns from what it touches; gameplay can still turn it */
    MPROPERTY(EditAnywhere, Tooltip("Touching other bodies never turns it; its angular velocity still does"))
    bool bFixedRotation = false;

    /** True for a small, fast body that must not pass through other moving bodies; every body already stops at static ones. It costs more */
    MPROPERTY(EditAnywhere, Tooltip("Also stops at fast moving bodies, not only at static ones; costs more"))
    bool bBullet = false;
};

// The shape that a 3D body touches with. On an entity without a Body 3D, the collider is a
// static body of its own, such as a wall or the ground. A sensor touches nothing: it only
// notices what is inside it, such as a pickup or a trigger zone
struct MSTRUCT(DisplayName("Collider 3D")) FCollider3DComponent final
{
    /** The shape */
    MPROPERTY(EditAnywhere)
    ECollider3DShape Shape = ECollider3DShape::Sphere;

    /** The radius of a sphere or a capsule, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Sphere | Capsule"))
    float Radius = 50.0f;

    /** The height of a capsule from end to end, along the entity's up axis, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Capsule"))
    float Height = 200.0f;

    /** The size of a box along the entity's forward, right and up axes, in centimeters; for a height field, X and Y are its size across */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("cm"), EditCondition("Shape == Box | HeightField"))
    FVector Size = FVector(100.0f, 100.0f, 100.0f);

    /** Where the shape's center is, from the entity, in centimeters along its forward, right and up axes; a mesh's collision sits where its art is */
    MPROPERTY(EditAnywhere, Units("cm"), EditCondition("Shape == Sphere | Box | Capsule | HeightField"))
    FVector Offset;

    /** The mesh whose collision the shape is, an asset id; none for the entity's Static Mesh */
    MPROPERTY(
        EditAnywhere, AssetType(FAssetsAssetTypes::Mesh), EditCondition("Shape == Mesh"), Tooltip("Empty for the entity's Static Mesh"))
    FAssetId Mesh;

    /** The 16-bit grayscale image of a height field, an asset id: its top row lies along the back edge (-X), its left column along the right edge (+Y) */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), EditCondition("Shape == HeightField"),
        Tooltip("16-bit grayscale PNG. Its top row is the back edge (-X), its left column the right edge (+Y)"))
    FAssetId HeightMap;

    /** The heights that black and white stand for in a height field, from the entity, in centimeters */
    MPROPERTY(EditAnywhere, Units("cm"), EditCondition("Shape == HeightField"),
        Tooltip("The heights of black (X) and white (Y), from the entity"))
    FVector2 HeightRange = FVector2(0.0f, 1000.0f);

    /** How heavy the shape is for its size, in kilograms per cubic meter: water is 1000; a dynamic body's mass comes from it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Density = 1000.0f;

    /** How much the shape grips what it slides on: 0 is ice */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Friction = 0.6f;

    /** How much speed a bounce keeps: 0 stops dead, 1 keeps it all. Of two shapes, the bouncier wins */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Restitution = 0.0f;

    /** The layer the shape is on, a name such as "Vehicle": casts and overlaps can leave layers out */
    MPROPERTY(EditAnywhere, Tooltip("A name, such as Vehicle. Casts and overlaps can leave a layer out"))
    FString Layer = FString("Default");

    /** True for a sensor, which touches nothing and only notices the bodies inside it */
    MPROPERTY(EditAnywhere, Tooltip("Touches nothing; it only notices the bodies inside it"))
    bool bSensor = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FCollider3DComponent& Other) const = default;
};

// Makes a dynamic Body 3D the wheel of its parent's body, such as a rover's: it turns about
// the parent's right axis, springs along the parent's up axis, and can steer about it. A motor
// drives it. Gameplay sets MotorSpeed, MaxMotorTorque and SteeringAngle to drive and brake
struct MSTRUCT(DisplayName("Wheel 3D")) FWheel3DComponent final
{
    /** How fast the motor turns the wheel, in degrees per second; a positive speed rolls it forward */
    MPROPERTY(
        EditAnywhere, Tooltip("In degrees per second; positive rolls the wheel forward. Gameplay sets it to drive"))
    float MotorSpeed = 0.0f;

    /** The most the motor can push to reach its speed, in newton meters; 0 lets the wheel turn freely. With a speed of 0 it brakes */
    MPROPERTY(EditAnywhere, ClampMin(0.0f),
        Tooltip("In newton meters; 0 lets the wheel turn freely. With a motor speed of 0, it brakes. Gameplay may "
                "change it every step"))
    float MaxMotorTorque = 0.0f;

    /** True for a wheel that steers */
    MPROPERTY(EditAnywhere)
    bool bSteering = false;

    /** Where the wheel steers to, in degrees about the parent's up axis; positive turns it right */
    MPROPERTY(EditAnywhere, Tooltip("In degrees; positive turns it right. Gameplay sets it to steer"))
    float SteeringAngle = 0.0f;

    /** The furthest the wheel steers either way, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(90.0f))
    float MaxSteeringAngle = 35.0f;

    /** How quickly the wheel turns to its steering angle, in times per second */
    MPROPERTY(EditAnywhere, ClampMin(0.1f))
    float SteeringFrequency = 5.0f;

    /** The most the steering can push, in newton meters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float MaxSteeringTorque = 500.0f;

    /** How fast the suspension springs back, in times per second; 0 holds the wheel rigidly */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float SuspensionFrequency = 4.0f;

    /** How quickly the suspension stops bouncing: 0 bounces on, 1 settles without a bounce */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float SuspensionDamping = 0.7f;

    /** How far the wheel can move up or down from where it is placed, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float SuspensionTravel = 20.0f;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FWheel3DComponent& Other) const = default;
};

// Joins the entity's Body 3D to another body where the entity is: Fixed holds the two together,
// Hinge lets them turn about Axis, between limits, and a motor can turn it. Without Other, it
// holds on to the parent's body, or else to the world where the entity is. Gameplay sets
// MotorSpeed and MaxMotorTorque to drive a hinge; any other change makes the joint again
struct MSTRUCT(DisplayName("Joint 3D")) FJoint3DComponent final
{
    /** How the joint holds the two bodies */
    MPROPERTY(EditAnywhere)
    EJoint3DType Type = EJoint3DType::Hinge;

    /** The entity whose body the joint holds on to; empty for the parent's body, or the world */
    MPROPERTY(EditAnywhere, Tooltip("Empty for the parent's body, or the world when the parent has none"))
    FEntityRef Other;

    /** The axis a hinge turns about, through the entity, along its forward, right and up axes */
    MPROPERTY(EditAnywhere, EditCondition("Type == Hinge"),
        Tooltip("Along the entity's forward (X), right (Y) and up (Z) axes"))
    FVector Axis = FVector::Up();

    /** True for a hinge that turns only between LowerAngle and UpperAngle */
    MPROPERTY(EditAnywhere, EditCondition("Type == Hinge"))
    bool bLimited = false;

    /** How far a limited hinge turns back from where it was placed, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(-178.0f), ClampMax(0.0f), Units("\xC2\xB0"), EditCondition("bLimited"))
    float LowerAngle = -45.0f;

    /** How far a limited hinge turns on from where it was placed, in degrees */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(178.0f), Units("\xC2\xB0"), EditCondition("bLimited"))
    float UpperAngle = 45.0f;

    /** How fast the motor turns the entity's body on the hinge, in degrees per second; about an Axis of Up, a positive speed turns forward toward right */
    MPROPERTY(EditAnywhere, EditCondition("Type == Hinge"),
        Tooltip("In degrees per second; about an Axis of Up, positive turns forward toward right. Gameplay sets it to "
                "drive the hinge"))
    float MotorSpeed = 0.0f;

    /** The most the motor can push to reach its speed, in newton meters; 0 lets the hinge turn freely. With a speed of 0 it holds */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), EditCondition("Type == Hinge"),
        Tooltip("In newton meters; 0 lets the hinge turn freely. With a motor speed of 0, it holds"))
    float MaxMotorTorque = 0.0f;

    /** True when the two bodies still touch each other */
    MPROPERTY(EditAnywhere, Tooltip("The joined bodies touch each other too"))
    bool bCollideConnected = false;

    /** True when every value is the same */
    [[nodiscard]] bool operator==(const FJoint3DComponent& Other) const = default;
};
