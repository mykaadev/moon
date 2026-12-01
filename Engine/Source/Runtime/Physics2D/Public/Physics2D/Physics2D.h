#pragma once

#include "CoreMinimal.h"
#include "World/Physics2DComponents.h"
#include "World/World.h"

// Two bodies that began to touch during a step, or a body that went into a sensor
struct FContact2D final
{
    /** One of them; the sensor, when there is one */
    FEntity A;

    /** The other */
    FEntity B;

    /** Where they touch, in centimeters on the 2D plane; for a sensor, where the body is */
    FVector2 Point;

    /** The direction from A to B where they touch, of length 1, on the 2D plane */
    FVector2 Normal;
};

// The 2D physics of a world. Each entity with a Body 2D or a Collider 2D, and a transform,
// has a body, which moves and collides once each fixed step, in the Physics tick group.
// Before the step, the physics takes what gameplay changed since the last one: a transform
// moves the body there at once, and a velocity steers it. After the step, it writes where each
// moving body ended up, and how fast it goes, back into the entity. Bodies lie on the scene's
// 2D plane, which is top-down for now, and the scene's World Settings give the gravity
//
//     World.AddSubsystem<MPhysics2D>(ETickGroup::Physics);    // the application does this
//
//     // In a PostPhysics behaviour
//     const MPhysics2D* Physics = World.GetSubsystem<MPhysics2D>();
//     for (const FContact2D& Contact : Physics->GetContacts()) { ... }
//
// Owner of:   a body for each entity that has one, which follows the entity
// Writes:     the transforms and the Body 2D velocities of moving bodies, each fixed step
// Reads:      GetContacts, IsTouching, GetTouching
// Events:     none; the contacts of the last step stay until the next step
// Uses:       the entities' Body 2D, Collider 2D and transform; the scene's settings
// Saved:      nothing; the components are the saved data
class MPhysics2D final : public MSubsystem
{
public: // Functions
    /** A physics world with no bodies yet */
    MPhysics2D();

    /** Destroys the bodies and the physics world */
    ~MPhysics2D() override;

    MPhysics2D(const MPhysics2D&) = delete;
    MPhysics2D& operator=(const MPhysics2D&) = delete;

    /** Takes what gameplay changed, steps the bodies, and writes where they ended up */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** The pairs that began to touch in the last step: two bodies, or a sensor and a body that went into it */
    [[nodiscard]] TArrayView<const FContact2D> GetContacts() const { return Contacts; }

    /** True while A and B touch, or while one of them is a sensor that the other is inside */
    [[nodiscard]] bool IsTouching(FEntity A, FEntity B) const;

    /** The entities that touch Entity now, or that are inside it when it is a sensor, in the order they began to */
    [[nodiscard]] TArray<FEntity> GetTouching(FEntity Entity) const;

    /** How many bodies there are now */
    [[nodiscard]] int32 GetBodyCount() const { return Bodies.Num(); }

    /** How many substeps each step takes: more is steadier for stacks and fast bodies, and costs more */
    static constexpr int32 SubStepCount = 4;

    /** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
    static constexpr float CentimetersPerMeter = 100.0f;

private: // Types
    /** A body, and what the physics last took from its entity or wrote into it */
    struct FBody
    {
        /** The entity */
        FEntity Entity;

        /** The physics body and its shape, as stored ids; the shape is 0 when there is no collider */
        uint64 BodyId = 0;
        uint64 ShapeId = 0;

        /** The settings the body was made with, to notice when they change */
        TOptional<FBody2DComponent> Settings;
        TOptional<FCollider2DComponent> Collider;

        /** The transform, velocity and turning that the physics last took or wrote */
        FTransform Transform;
        FVector2 Velocity;
        float AngularVelocity = 0.0f;

        /** True when the entity still wants the body this step */
        bool bWanted = false;
    };

private:
    /** Makes, changes and removes bodies so they follow the entities, and passes on what gameplay changed */
    void TakeFromEntities(MWorld& World);

    /** Makes the body of Body.Entity, with its settings and collider */
    void MakeBody(FBody& Body, const struct FTransformComponent& Transform);

    /** Destroys Body's physics body, and forgets what it touched */
    void DestroyBody(const FBody& Body);

    /** Writes where each moving body ended up, and its velocity, into its entity */
    void WriteToEntities();

    /** Reads the contacts and sensor events of the step */
    void ReadEvents(MWorld& World);

    /** Draws the recent contacts and the velocities, when the world's debug drawing shows them */
    void DrawDebug(MWorld& World, float FixedDeltaTime);

    /** The entity of the body that the stored shape id ShapeId belongs to, or an invalid handle */
    [[nodiscard]] FEntity FindShapeEntity(MWorld& World, uint64 ShapeId) const;

    /** Adds or removes the pair A, B from what touches */
    void SetTouching(FEntity A, FEntity B, bool bTouching);

    /** True when A and B make the same body: everything but the velocities is the same */
    [[nodiscard]] static bool HasSameSettings(const FBody2DComponent& A, const FBody2DComponent& B);

private: // Variables
    /** The physics world, as a stored id */
    uint32 WorldId = 0;

    /** The bodies, in the order they were made, which keeps every step the same for the same history */
    TArray<FBody> Bodies;

    /** Where each entity's body is in Bodies, by the entity's number */
    TMap<uint32, int32> BodyIndices;

    /** The contacts that began in the last step */
    TArray<FContact2D> Contacts;

    /** The pairs that touch now, in the order they began to */
    TArray<FContact2D> Touching;

    /** A contact that began a short time ago, still drawn */
    struct FRecentContact
    {
        /** Where and which way */
        FContact2D Contact;

        /** Seconds before it stops being drawn */
        float TimeLeft = 0.0f;
    };

    /** The contacts that began a short time ago, for debug drawing */
    TArray<FRecentContact> RecentContacts;

    /** How long a contact stays drawn, in seconds */
    static constexpr float ContactDrawTime = 0.5f;

    /** The gravity the physics world has, in centimeters per second squared */
    FVector2 Gravity;
};
