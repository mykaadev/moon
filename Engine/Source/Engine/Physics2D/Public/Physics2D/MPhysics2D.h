#pragma once

#include "CoreMinimal.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Physics2D/Physics2DTypes.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

// The 2D physics of a world. Each entity with a Body 2D or a Collider 2D, and a transform,
// has a body, which moves and collides once each fixed step, in the Physics tick group.
// Before the step, the physics takes the entities that gameplay changed since the last one: a
// transform moves the body there at once, and a velocity steers it. After the step, it writes where each
// moving body ended up, and how fast it goes, back into the entity. Bodies lie on the scene's
// 2D plane, top-down or side
//
//     MPhysics2D::RegisterComponents(Types);                  // the module does these at startup
//     MPhysics2D::RegisterSubsystem(Types, &Jobs, &Debug);
//
//     // In a PostPhysics behavior
//     const MPhysics2D* Physics = World.GetSubsystem<MPhysics2D>();    // null until the first body or collider
//     for (const FContact2D& Contact : Physics->GetContacts()) { ... }
class MPhysics2D final : public MSubsystem
{
public: // Functions
    /** Registers the physics' components and scene settings with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /**
     * Registers the subsystem with Types, which worlds make with their first Body 2D or Collider 2D;
     * with Debug, also its debug drawing. Jobs, when set, splits the work of each world's physics over threads
     */
    static void RegisterSubsystem(class MComponentRegistry& Types, class MJobSystem* InJobs, class MDebugDraw* InDebug);

    /**
     * A physics world with no bodies yet. With Jobs, Box2D splits its work over the job system's
     * threads; the results do not depend on how many there are
     */
    explicit MPhysics2D(class MJobSystem* InJobs = nullptr);

    /** Destroys the bodies and the physics world */
    ~MPhysics2D() override;

    MPhysics2D(const MPhysics2D&) = delete;
    MPhysics2D& operator=(const MPhysics2D&) = delete;

    /** Takes what gameplay changed, steps the bodies, and writes where they ended up */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Moves every body with the world's origin, keeping its velocity and contacts */
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;

    /** The pairs that began to touch in the last step: two bodies, or a sensor and a body that went into it */
    [[nodiscard]] TArrayView<const FContact2D> GetContacts() const { return Contacts; }

    /** True while A and B touch, or while one of them is a sensor that the other is inside */
    [[nodiscard]] bool IsTouching(MEntity A, MEntity B) const;

    /** The entities that touch Entity now, or that are inside it when it is a sensor, in the order they began to */
    [[nodiscard]] TArray<MEntity> GetTouching(MEntity Entity) const;

    /** How many bodies there are now */
    [[nodiscard]] int32 GetBodyCount() const { return Bodies.Num(); }

    /**
     * How many entities with a body, or that had one, the last step took because their transform,
     * body or collider changed; 0 for a world at rest
     */
    [[nodiscard]] int32 GetTakenCount() const { return TakenCount; }

    /** How many substeps each step takes: more is steadier for stacks and fast bodies, and costs more */
    static constexpr int32 SubStepCount = 4;

    /** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
    static constexpr float CentimetersPerMeter = 100.0f;

private: // Types
    /** A body, and what the physics last took from its entity or wrote into it */
    struct FBody
    {
        /** The entity */
        MEntity Entity;

        /** The physics body and its shape, as stored ids; the shape is 0 when there is no collider */
        uint64 BodyId = 0;
        uint64 ShapeId = 0;

        /** The settings the body was made with, to notice when they change */
        TOptional<FBody2DComponent> Settings;
        TOptional<FCollider2DComponent> Collider;

        /** The world transform, velocity and turning that the physics last took or wrote */
        FTransform Transform;
        FVector2 Velocity;
        float AngularVelocity = 0.0f;
    };

    /** A contact that began a short time ago, still drawn */
    struct FRecentContact
    {
        /** Where and which way */
        FContact2D Contact;

        /** Seconds before it stops being drawn */
        float TimeLeft = 0.0f;
    };

private:
    /** Makes, changes and removes the bodies of the entities that changed, and passes on what gameplay changed */
    void TakeFromEntities(MWorld& World);

    /** Makes, makes again or removes Entity's body to follow its components, then passes on its transform and velocities */
    void TakeEntity(MEntity Entity);

    /** Destroys the body at Index in Bodies; the last body takes its place */
    void RemoveBody(int32 Index);

    /** Makes the body of Body.Entity at WorldTransform, with its settings and collider */
    void MakeBody(FBody& Body, const FTransform& WorldTransform);

    /** Destroys Body's physics body, and forgets what it touched */
    void DestroyBody(const FBody& Body);

    /** Writes where each moving body ended up, and its velocity, into its entity */
    void WriteToEntities();

    /** Reads the contacts and sensor events of the step */
    void ReadEvents(MWorld& World);

    /** Draws the recent contacts and the velocities, when the world's debug drawing shows them */
    void DrawDebug(MWorld& World, float FixedDeltaTime);

    /** Adds or removes the pair A, B from what touches; a pair that stops touching is kept in Ended */
    void SetTouching(MEntity A, MEntity B, bool bTouching);

    /** Fires the touch events of the entities whose touches began or ended in the step */
    void FireEvents(MWorld& World);

    /** Fires Entity's touch begin event with Touch, when it has one and the other entity is still there */
    static void FireTouchBegin(MWorld& World, MEntity Entity, const FTouch2D& Touch);

    /** Fires Entity's touch end event with Other, when it has one and Other is still there */
    static void FireTouchEnd(MWorld& World, MEntity Entity, MEntity Other);

    /** True when Pair is A and B, in either order */
    [[nodiscard]] static bool IsPair(const FContact2D& Pair, MEntity A, MEntity B);

    /** True when Entity should have a body: it is there, switched on, with a transform and a Body 2D or Collider 2D */
    [[nodiscard]] static bool WantsBody(MEntity Entity);

    /** True when A and B make the same body: everything but the velocities is the same */
    [[nodiscard]] static bool HasSameSettings(const FBody2DComponent& A, const FBody2DComponent& B);

private: // Variables
    /** The job system that runs Box2D's tasks, or null to run them on the calling thread */
    class MJobSystem* Jobs = nullptr;

    /** Box2D's tasks of the current step, until Box2D finishes them */
    TArray<TUniquePtr<struct FJobHandle>> Tasks;

    /** The physics world, as a stored id */
    uint32 WorldId = 0;

    /** The bodies; the last takes the place of a removed one, which keeps every step the same for the same history */
    TArray<FBody> Bodies;

    /** The change list of the entities whose transform, body or collider changed; none before the first update */
    int32 Changes = IndexNone;

    /** How many entities with a body, or that had one, the last take took */
    int32 TakenCount = 0;

    /** Where each entity's body is in Bodies, by the entity's number */
    TMap<uint32, int32> BodyIndices;

    /** The contacts that began in the last step */
    TArray<FContact2D> Contacts;

    /** The pairs that touch now, in the order they began to */
    TArray<FContact2D> Touching;

    /** The pairs that stopped touching in the last step */
    TArray<FContact2D> Ended;

    /** The contacts that began a short time ago, for debug drawing */
    TArray<FRecentContact> RecentContacts;

    /** How long a contact stays drawn, in seconds */
    static constexpr float ContactDrawTime = 0.5f;

    /** The gravity the physics world has, in centimeters per second squared */
    FVector2 Gravity;

    /** The scene's plane, on which the bodies lie */
    FScenePlane Plane;
};
