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
//     MPhysics2D::RegisterSubsystem(Types);
//
//     // In a PostPhysics behavior
//     const MPhysics2D* Physics = World.FindSubsystem<MPhysics2D>();    // null until the first body or collider
//     for (const FContact2D& Contact : Physics->GetContacts()) { ... }
class MPhysics2D final : public MSubsystem
{
public: // Functions
    /** Registers the physics' components and scene settings with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem with Types, which worlds make with their first Body 2D or Collider 2D */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A physics subsystem whose world Initialize makes */
    MPhysics2D() = default;

    /**
     * Makes the physics world, with no bodies yet. With the session's jobs, Box2D splits its work
     * over their threads; the results do not depend on how many there are
     */
    void Initialize(class MSession& Session) override;

    /** Destroys the bodies and the physics world */
    ~MPhysics2D() override;

    MPhysics2D(const MPhysics2D&) = delete;
    MPhysics2D& operator=(const MPhysics2D&) = delete;

    /** Takes what gameplay changed, steps the bodies, and writes where they ended up */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Moves every body with the world's origin, keeping its velocity and contacts */
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;

    /** Adds to Out the shape of each collider of World that Debug shows, read from its components, so an editor's world shows them too */
    void AddDebugShapes(MWorld& World, const class MDebugDraw& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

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

    /** A touching pair, and how many of their shapes touch */
    struct FTouch
    {
        /** True when the pair is A and B, in either order */
        [[nodiscard]] bool IsPair(MEntity InA, MEntity InB) const
        {
            return (A == InA && B == InB) || (A == InB && B == InA);
        }

        /** The two entities, in the order they began to touch */
        MEntity A;
        MEntity B;

        /** How many pairs of their shapes touch: two sensors inside each other touch once */
        int32 ShapePairs = 0;
    };

private: // Functions
    /** Makes the Box2D world, which splits its step over Jobs when they have workers */
    void MakePhysicsWorld();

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

    /** Counts Entity's touching pairs again from zero, after its shape left: a pair whose shapes touch again after the next step goes on without events, any other ends */
    void ForgetTouches(MEntity Entity);

    /** Writes where each moving body ended up, and its velocity, into its entity */
    void WriteToEntities();

    /** Reads the contacts and sensor events of the step */
    void ReadEvents(MWorld& World);

    /** Ends each forgotten pair whose shapes did not begin touching again */
    void EndForgottenTouches();

    /** Draws the recent contacts and the velocities, when the world's debug drawing shows them */
    void DrawDebug(MWorld& World);

    /** Counts one pair of shapes of A and B that began or stopped touching; returns true when A and B began or stopped touching as a whole. A pair that stops touching is kept in Ended */
    bool SetTouching(MEntity A, MEntity B, bool bTouching);

    /** Fires the touch events of the entities whose touches began or ended in the step */
    void FireEvents(MWorld& World);

    /** Fires Entity's touch begin event with Touch, when it has one and the other entity is still there */
    static void FireTouchBegin(MWorld& World, MEntity Entity, const FTouch2D& Touch);

    /** Fires Entity's touch end event with Other, when it has one and Other is still there */
    static void FireTouchEnd(MWorld& World, MEntity Entity, MEntity Other);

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
    TArray<FTouch> Touching;

    /** The pairs that stopped touching in the last step */
    TArray<FTouch> Ended;

    /** The gravity the physics world has, in centimeters per second squared */
    FVector2 Gravity;

    /** The scene's plane, on which the bodies lie */
    FScenePlane Plane;
};
