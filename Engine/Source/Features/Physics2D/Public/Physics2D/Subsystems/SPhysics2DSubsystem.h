#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Components/COutlines2DComponent.h"
#include "Physics2D/Types/Physics2DTypes.h"
#include "World/Objects/MTouchingPairs.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/TEntityMap.h"

// The 2D physics of a world: each entity with a Body 2D, a Collider 2D or outlines has a body
class SPhysics2DSubsystem final : public SSubsystem, public ISolids
{
public: // Functions
    /** Registers the subsystem with Types, which worlds make with their first Body 2D or Collider 2D */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A physics subsystem whose world Initialize makes */
    SPhysics2DSubsystem();

    /** Makes the physics world, with no bodies yet; results do not depend on thread count */
    void Initialize(class MSession& Session) override;

    /** Destroys the bodies and the physics world */
    ~SPhysics2DSubsystem() override;

    SPhysics2DSubsystem(const SPhysics2DSubsystem&) = delete;
    SPhysics2DSubsystem& operator=(const SPhysics2DSubsystem&) = delete;

    /** Takes what gameplay changed, steps the bodies, and writes where they ended up */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Moves every body with the world's origin, keeping its velocity and contacts */
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;

    /** Adds to Out the shape of each collider of World that Debug shows */
    void AddDebugShapes(MWorld& World, const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** The pairs that began to touch in the last step */
    [[nodiscard]] TArrayView<const FContact2D> GetContacts() const { return Contacts; }

    /** True while A and B touch, or while one of them is a sensor that the other is inside */
    [[nodiscard]] bool IsTouching(FEntity A, FEntity B) const;

    /** The entities that touch Entity now, or are inside it as a sensor */
    [[nodiscard]] TArray<FEntity> GetTouching(FEntity Entity) const;

    /** The first collider that the line From to To meets, in centimeters on the 2D plane. No sensors, and none that From is inside */
    [[nodiscard]] TOptional<FHit2D> CastRay(FVector2 From, FVector2 To) const;

    //~ Begin ISolids
    [[nodiscard]] TOptional<FSolidHit> FindSolid(const FVector& From, const FVector& To) const override;
    [[nodiscard]] TOptional<FVector> FindLastStill(const FVector& From, const FVector& To) const override;
    [[nodiscard]] uint64 GetStillNumber(const FVector& Min, const FVector& Max) const override;
    [[nodiscard]] bool MayHaveSolid(const FVector& Min, const FVector& Max) const override;
    void AddBodies(MWorld& World, const FVector& Min, const FVector& Max, TArray<FSolidBody>& Out) const override;
    [[nodiscard]] TOptional<FCharacterBody> FindCharacterBody(FEntity Entity) const override;
    [[nodiscard]] FCharacterMoved MoveCharacter(const FCharacterMove& Move, float DeltaTime) const override;
    TOptional<float> Push(FEntity Entity, const FVector& Direction, float Speed, float MostImpulse) override;
    [[nodiscard]] TOptional<FLooseBody> FindLooseBody(FEntity Entity) const override;
    void AddForceAt(FEntity Entity, const FVector& Force, const FVector& Point) override;
    //~ End ISolids
    [[nodiscard]] ISolids* GetSolids() override { return this; }

    /** The entity of the body that the stored shape id ShapeId belongs to, or an invalid handle */
    [[nodiscard]] FEntity FindShapeEntity(uint64 ShapeId) const;

    /** Adds every body and what touches now to Out, for a tool */
    void AddDebugBodies(struct FDebugBodies& Out) const;

    /** How many bodies there are now */
    [[nodiscard]] int32 GetBodyCount() const { return Bodies.Num(); }

    /** How many entities the last step took because they changed; 0 for a world at rest */
    [[nodiscard]] int32 GetTakenCount() const { return TakenCount; }

    /** How many substeps each step takes: more is steadier for stacks and fast bodies, and costs more */
    static constexpr int32 SubStepCount = 4;

    /** From how many awake bodies and contacts on a step is split. For fewer, waiting for the workers takes longer than the step */
    static constexpr int32 WorkToSplit = 4000;

private: // Types
    /** A piece of an outline, and the physics shapes of its sides, as stored ids */
    struct FOutlinePiece
    {
        TSharedPtr<const FOutline2D> Piece;
        TArray<uint64> Shapes;
    };

    /** A body, and what the physics last took from its entity or wrote into it */
    struct FBody
    {
        /** The entity */
        FEntity Entity;

        /** The physics body, as a stored id */
        uint64 BodyId = 0;

        /** The settings the body was made with, to notice when they change */
        TOptional<CBody2DComponent> Settings;
        TOptional<CCollider2DComponent> Collider;

        /** The pieces of its outlines, and how those grip and bounce */
        TArray<FOutlinePiece> Pieces;
        float OutlineFriction = 0.0f;
        float OutlineRestitution = 0.0f;

        /** The world transform, velocity and turning that the physics last took or wrote */
        FTransform Transform;
        FVector2 Velocity;
        float AngularVelocity = 0.0f;

        /** True when gameplay changed it or it is awake, so it is written back after the step */
        bool bMoved = false;
    };

private: // Functions
    /** The body of Entity when physics moves it by itself, or null */
    [[nodiscard]] const FBody* FindDynamic(FEntity Entity) const;

    /** Makes the Box2D world, which can split its step over Jobs when they have workers */
    void MakePhysicsWorld();

    /** Steps the Box2D world, on the workers when there is enough to do */
    void StepPhysicsWorld(float FixedDeltaTime);

    /** Makes, changes and removes the bodies of the entities that changed */
    void TakeFromEntities(MWorld& World);

    /** Puts the entities that something else than the last step moved on the list Changes. True when one with a joint moved or got
        another parent */
    bool AddMoved(MWorld& World);

    /** Makes, remakes or removes Entity's body to follow its components, then passes on its state */
    void TakeEntity(FEntity Entity);

    /** Destroys the body at Index in Bodies; the last body takes its place */
    void RemoveBody(int32 Index);

    /** Makes the body of Body.Entity at WorldTransform, with its settings and collider */
    void MakeBody(FBody& Body, const FTransform& WorldTransform);

    /** Gives the physics body of Body the pieces of its entity's outlines, and changes only those that are others than before */
    void TakeOutlines(FBody& Body);

    /** Takes the shapes of Piece, one of Body's, out of the physics world. What touched them is awake then */
    void RemovePiece(const FBody& Body, FOutlinePiece& Piece);

    /** Destroys Body's physics body, and forgets what it touched */
    void DestroyBody(const FBody& Body);

    /** Counts Entity's touching pairs again from zero after its shape left */
    void ForgetTouches(FEntity Entity);

    /** Writes where each moving body ended up, and its velocity, into its entity */
    void WriteToEntities();

    /** Writes Body's place and velocity when it moved, after those of the body above it */
    void WriteBody(FBody& Body);

    /** Reads the contacts and sensor events of the step */
    void ReadEvents(MWorld& World);

    /** Draws the recent contacts and the velocities, when the world's debug drawing shows them */
    void DrawDebug(MWorld& World);

    /** Calls Found with Context for each shape near the box from Min to Max, until it says false; for none in a 3D scene */
    void OverlapShapes(const FVector& Min, const FVector& Max, bool (*Found)(struct b2ShapeId Shape, void* Context), void* Context) const;

    /** Fires the touch events of the entities whose touches began or ended in the step */
    void FireEvents(MWorld& World);

    /** Fires Entity's touch begin event with Touch */
    static void FireTouchBegin(MWorld& World, FEntity Entity, const FTouch2D& Touch);

    /** Fires Entity's touch end event with Other, when it has one and Other is still there */
    static void FireTouchEnd(MWorld& World, FEntity Entity, FEntity Other);

    /** True when Entity should have a body */
    [[nodiscard]] static bool WantsBody(FEntity Entity);

    /** True when A and B make the same body: everything but the velocities is the same */
    [[nodiscard]] static bool HasSameSettings(const CBody2DComponent& A, const CBody2DComponent& B);

private: // Variables
    /** The job system that runs Box2D's tasks, or null to run them on the calling thread */
    class MJobSystem* Jobs = nullptr;

    /** Box2D's tasks of the current step, until Box2D finishes them */
    TArray<TUniquePtr<struct FJobHandle>> Tasks;

    /** True while Box2D's tasks go to the workers; else each runs at once */
    bool bSplitsStep = false;

    /** The physics world, as a stored id */
    uint32 WorldId = 0;

    /** The bodies; the last takes the place of a removed one */
    TArray<FBody> Bodies;

    /** The change list of the entities that moved, also those that the step moved */
    int32 Moves = IndexNone;

    /** The change list of the entities whose body, collider or other physics data changed, and not by the step itself */
    int32 Changes = IndexNone;

    /** How many entities with a body, or that had one, the last take took */
    int32 TakenCount = 0;

    /** Where each entity's body is in Bodies, by the entity's number */
    TEntityMap<int32> BodyIndices;

    /** The joints that hold bodies together */
    TUniquePtr<class MJoints2D> Joints;

    /** The contacts that began in the last step */
    TArray<FContact2D> Contacts;

    /** The pairs that touch now, and those that stopped touching in the last step */
    MTouchingPairs Touches;

    /** The gravity the physics world has, in centimeters per second squared */
    FVector2 Gravity;

    /** The scene's plane, on which the bodies lie */
    FScenePlane Plane;
};
