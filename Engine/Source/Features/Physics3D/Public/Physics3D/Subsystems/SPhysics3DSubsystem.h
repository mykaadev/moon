#pragma once

#include "Core/CoreMinimal.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"
#include "Physics3D/Types/Physics3DTypes.h"
#include "World/Objects/MWorld.h"

// The 3D physics of a world: each entity with a Body 3D or Collider 3D has a body
class SPhysics3DSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, made on the first Body 3D or Collider 3D */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A physics subsystem whose world Initialize makes */
    SPhysics3DSubsystem();

    /** Makes the physics world, with no bodies yet */
    void Initialize(class MSession& Session) override;

    /** Destroys the bodies, the physics world, and the shapes made from assets */
    ~SPhysics3DSubsystem() override;

    SPhysics3DSubsystem(const SPhysics3DSubsystem&) = delete;
    SPhysics3DSubsystem& operator=(const SPhysics3DSubsystem&) = delete;

    /** Takes gameplay changes, steps the bodies, writes results, then fires touch events */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** In an editor's world, makes, changes and removes bodies to follow entities, without a step */
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    /** Reads and builds the collision that Entities' Mesh colliders need, and keeps it, so bodies made later, such as copies of a prefab, have it at once */
    void Prepare(TArrayView<const FEntity> Entities);

    /** The pairs that began to touch in the last step */
    [[nodiscard]] TArrayView<const FContact3D> GetContacts() const { return Contacts; }

    /** True while A and B touch with Body 3D Events involved, or a sensor holds the other */
    [[nodiscard]] bool IsTouching(FEntity A, FEntity B) const;

    /** The entities that touch Entity now, in the order they began to */
    [[nodiscard]] TArray<FEntity> GetTouching(FEntity Entity) const;

    /** The first collider on Layers that the line From to To meets, in centimeters */
    [[nodiscard]] TOptional<FHit3D> CastRay(
        const FVector& From, const FVector& To, FEntity Ignored = {}, uint64 Layers = AllLayers) const;

    /** The first collider on Layers that a ball of Radius meets from From to To, in centimeters */
    [[nodiscard]] TOptional<FHit3D> CastSphere(
        const FVector& From, const FVector& To, float Radius, FEntity Ignored = {}, uint64 Layers = AllLayers) const;

    /** Where the line From to To meets the last collider on Layers that does not move by itself, such as the ground under a house */
    [[nodiscard]] TOptional<FVector> FindLastStill(const FVector& From, const FVector& To, uint64 Layers = AllLayers) const;

    /** A number for the colliders on Layers near the box from Min to Max that do not move by themselves. It is another one when some
     * came, went or moved. Quick, to tell whether something has to be looked at again */
    [[nodiscard]] uint64 GetStillNumber(const FVector& Min, const FVector& Max, uint64 Layers = AllLayers) const;

    /** True when no collider on Layers comes close to the box from Min to Max. Quicker than any cast, to leave many of them out at once */
    [[nodiscard]] bool IsClear(const FVector& Min, const FVector& Max, uint64 Layers = AllLayers) const;

    /** The entities whose colliders on Layers overlap a ball of Radius around Center, no sensors */
    [[nodiscard]] TArray<FEntity> OverlapSphere(const FVector& Center, float Radius, uint64 Layers = AllLayers) const;

    /** The entities whose colliders on Layers overlap a box around Center, no sensors */
    [[nodiscard]] TArray<FEntity> OverlapBox(
        const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers = AllLayers) const;

    /** Pushes Entity's dynamic body once at its center of mass; Impulse in kg times cm per second */
    void AddImpulse(FEntity Entity, const FVector& Impulse);

    /** Pushes Entity's dynamic body once at Point, which also turns it off center */
    void AddImpulseAt(FEntity Entity, const FVector& Impulse, const FVector& Point);

    /** Pushes Entity's dynamic body through the next step; call it each fixed step it lasts */
    void AddForce(FEntity Entity, const FVector& Force);

    /** Pushes Entity's dynamic body through the next step at Point */
    void AddForceAt(FEntity Entity, const FVector& Force, const FVector& Point);

    /** Where a character ends up for Move over DeltaTime seconds; it changes nothing */
    [[nodiscard]] FCharacterMoved3D MoveCharacter(const FCharacterMove3D& Move, float DeltaTime) const;

    /** The bit of the collider layer named Layer, for casts and overlaps; 0 for an unused name */
    [[nodiscard]] uint64 GetLayerMask(FStringView Layer) const;

    /** How fast the wheel Wheel turns on its parent, in degrees per second */
    [[nodiscard]] float GetWheelSpinSpeed(FEntity Wheel) const;

    /** How many shapes Entity's body has; 0 without a body */
    [[nodiscard]] int32 GetShapeCount(FEntity Entity) const;

    /** How heavy Entity's body is, in kilograms; 0 for a static body or none */
    [[nodiscard]] float GetMass(FEntity Entity) const;

    /** Moves the engine's origin by Offset, in centimeters */
    void OnOriginShifted(MWorld&, const FVector& Offset) override;

    /** Adds to Out the lines of each 3D collider and joint of World that Debug shows */
    void AddDebugShapes(MWorld& World, const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** Entity's body, as a stored id, to read the shapes it has; 0 without one */
    [[nodiscard]] uint64 FindBodyId(FEntity Entity) const;

    /** True when Entity's Mesh collider uses the art's pieces */
    [[nodiscard]] bool HasArtCollision(FEntity Entity) const;

    /** The heights of the image Id while a height field uses them; null otherwise */
    [[nodiscard]] const struct FGrayImage* FindHeightMap(FAssetId Id) const;

    /** Adds every body and what touches now to Out, for a tool */
    void AddDebugBodies(struct FDebugBodies& Out) const;

    /** How many bodies there are now */
    [[nodiscard]] int32 GetBodyCount() const { return Bodies.Num(); }

    /** How many entities the last step took because they changed; 0 for a world at rest */
    [[nodiscard]] int32 GetTakenCount() const { return TakenCount; }

    /** Collider as the physics builds it on an entity of world scale Scale */
    [[nodiscard]] static CCollider3DComponent GetScaledCollider(
        const CCollider3DComponent& Collider, const FVector& Scale);

    /** Every collider layer, for casts and overlaps */
    static constexpr uint64 AllLayers = ~uint64{0};

    /** How many collider layers there can be: one per bit of a mask */
    static constexpr int32 MaxLayers = 64;

    /** How many substeps each step takes: more is steadier for stacks and fast bodies, and costs more */
    static constexpr int32 SubStepCount = 4;

    /** From how many awake bodies and contacts on a step is split. For fewer, waiting for the workers takes longer than the step */
    static constexpr int32 WorkToSplit = 1500;

private: // Types
    /** The collision of the meshes and the heights of the images that colliders use */
    class MCollisions;

    /** A mesh asset whose collision a collider uses, and the part of it the entity draws */
    struct FMeshKey
    {
        /** Constructor */
        FMeshKey() = default;

        /** Constructor */
        explicit FMeshKey(FAssetId InId, uint64 InPart = 0)
            : Id(InId),
              Part(InPart)
        {
        }

        /** The mesh asset */
        FAssetId Id;

        /** The number that names the part, as the mesh library gives it; 0 for the mesh's body */
        uint64 Part = 0;

        /** True when both name the same part of the same mesh */
        [[nodiscard]] bool operator==(const FMeshKey& Other) const = default;

        /** The key's hash, for maps */
        [[nodiscard]] uint64 GetTypeHash() const { return HashCombine(Id.GetTypeHash(), Part); }
    };

    /** A body, and what the physics last took from its entity or wrote into it */
    struct FBody
    {
        /** The entity */
        FEntity Entity;

        /** The physics body, as a stored id */
        uint64 BodyId = 0;

        /** The wheel joint to the parent's body, and that body, as stored ids; 0 without one */
        uint64 WheelJointId = 0;
        uint64 WheelParentId = 0;

        /** The Joint 3D's joint and held body as stored ids; 0 without one, body 0 for the world */
        uint64 JointId = 0;
        uint64 JointOtherId = 0;

        /** The static body a joint to the world holds on to, as a stored id; 0 without one */
        uint64 AnchorId = 0;

        /** The settings the body has now, to notice changes, with the last velocities */
        TOptional<CBody3DComponent> Settings;
        TOptional<CCollider3DComponent> Collider;

        /** The wheel settings the joint has now */
        TOptional<CWheel3DComponent> Wheel;

        /** The Joint 3D settings the joint has now */
        TOptional<CJoint3DComponent> Joint;

        /** The mesh and part whose collision a Mesh collider's shapes come from; none for other shapes */
        FMeshKey MeshKey;

        /** The world transform the physics last took or wrote */
        FTransform Transform;

        /** How many teleports of the entity the physics has taken */
        uint32 Teleports = 0;

        /** A height field's heights, which its shape uses until the body is destroyed; owned */
        struct b3HeightFieldData* HeightField = nullptr;

        /** How many times a static body was moved, to warn once about one that moves again and again */
        int32 StaticMoves = 0;

        /** True once an uneven scale was reported on the body's round shapes */
        bool bStretchWarned = false;

        /** True once the body was reported too heavy for Box3D and made lighter */
        bool bHeavyWarned = false;

        /** True once a Joint 3D on the entity was reported to hold on to an entity without a body */
        bool bJointWarned = false;

        /** True when the body was made as a wheel, which may turn fast */
        bool bWheel = false;

        /** True when the entity has Body 3D Events, so its shapes report what they touch */
        bool bListens = false;

        /** False while the entity is switched off: the body is out of the physics world */
        bool bEnabled = true;

        /** True while a kinematic body sweeps to the place it was sent to in this step */
        bool bTargeted = false;

        /** True while the body's place is written back after the step that moved it */
        bool bMoved = false;
    };

    /** An impulse or a force that waits for the next step */
    struct FPush
    {
        /** The entity whose body it pushes */
        FEntity Entity;

        /** The impulse or the force, in the engine's measures */
        FVector Amount;

        /** Where it pushes, in centimeters in the world; unset for the center of mass */
        TOptional<FVector> Point;

        /** True for a force, which lasts the whole step */
        bool bForce = false;
    };

    /** A touching pair, and how many of their shapes touch */
    struct FTouch
    {
        /** True when the pair is A and B, in either order */
        [[nodiscard]] bool IsPair(FEntity InA, FEntity InB) const
        {
            return (A == InA && B == InB) || (A == InB && B == InA);
        }

        /** The two entities, in the order they began to touch */
        FEntity A;
        FEntity B;

        /** How many pairs of their shapes touch: a body of several shapes touches once */
        int32 ShapePairs = 0;
    };

private: // Functions
    /** Makes the Box3D world, which can split its step over Jobs when they have workers */
    void MakePhysicsWorld();

    /** Steps the Box3D world, on the workers when there is enough to do */
    void StepPhysicsWorld(float FixedDeltaTime);

    /** Makes, changes and removes bodies to follow entities; StepTime is 0 when no step comes */
    void TakeFromEntities(MWorld& World, float StepTime);

    /** Takes Entity's changes: makes, changes, switches or destroys its body */
    void TakeEntity(FEntity Entity, float StepTime);

    /** The body of Entity, made when Index is null, else changed to follow the entity */
    FBody& MakeOrChangeBody(FEntity Entity, const int32* Index);

    /** Takes Body out of the physics world while its entity is switched off */
    void TakeEnabled(FBody& Body);

    /** Moves Body to Transform, swept there if kinematic */
    void TakeTransform(FBody& Body, const struct CTransformComponent& Transform, float StepTime);

    /** Changes Body in place to follow Settings, NewCollider and Scale, each only when changed */
    void ChangeBody(FBody& Body, const CBody3DComponent* Settings, const TOptional<CCollider3DComponent>& NewCollider,
        const FVector& Scale);

    /** Destroys Body's shapes and makes them again from its collider, on the same body */
    void RemakeShapes(FBody& Body);

    /** Applies the material and layer of NewCollider to Body's shapes */
    void ChangeMaterial(FBody& Body, const CCollider3DComponent& NewCollider);

    /** Counts Entity's touching pairs again from zero after its shapes changed or left */
    void ForgetTouches(FEntity Entity);

    /** Destroys the body at Index in Bodies, and moves the last body into its place */
    void RemoveBody(int32 Index);

    /** Makes the body of Body.Entity at WorldTransform, with its settings and collider */
    void MakeBody(FBody& Body, const FTransform& WorldTransform);

    /** Adds the shape of Collider to the body Body */
    void MakeShape(FBody& Body, const CCollider3DComponent& Collider);

    /** The shape definition of Collider on Body: material, layer and events */
    [[nodiscard]] struct b3ShapeDef GetShapeDef(FBody& Body, const CCollider3DComponent& Collider, bool bRoundPieces);

    /** Adds the height field of Collider's image to Body as Shape describes it */
    void MakeHeightFieldShape(FBody& Body, const CCollider3DComponent& Collider, const struct b3ShapeDef& Shape);

    /** Gives Body the mass of its shapes, once all are made */
    static void ApplyMass(FBody& Body);

    /** Lightens the shapes of Body by one factor when its inertia would overflow Box3D */
    static void LimitInertia(FBody& Body);

    /** Destroys Body's physics body, joints and height field, and forgets its touches */
    void DestroyBody(FBody& Body);

    /** Destroys Body's height field, when it has one */
    void DestroyHeightField(FBody& Body);

    /** Makes, changes and removes the wheel and Joint 3D joints of touched entities */
    void TakeJoints();

    /** Makes, changes or removes Body's wheel joint to its parent's body */
    void TakeWheel(FBody& Body);

    /** Makes, changes or removes Body's Joint 3D joint to the other body, or to an anchor in the world */
    void TakeJoint(FBody& Body);

    /** True when Joint holds on to a body, given in OutOtherId; 0 means a world anchor */
    bool FindJointOther(FBody& Body, const CJoint3DComponent& Joint, uint64& OutOtherId);

    /** Makes Body's Joint to the body OtherId, or to a new anchor in the world when it is 0 */
    void MakeJoint(FBody& Body, const CJoint3DComponent& Joint, uint64 OtherId);

    /** Destroys Body's wheel joint */
    void DestroyWheel(FBody& Body);

    /** Destroys Body's Joint 3D joint and its anchor */
    void DestroyJoint(FBody& Body);

    /** Keeps an impulse or force on Entity's body for the next step */
    void AddPush(FEntity Entity, const FVector& Amount, const TOptional<FVector>& Point, bool bForce);

    /** Gives the bodies the impulses and forces that waited for this step */
    void ApplyPushes();

    /** Writes where each moved body ended up, and its velocities, into its entity */
    void WriteToEntities();

    /** The indices of the bodies the step moved on their own, each marked as moved */
    [[nodiscard]] TArray<int32> FindMovedBodies();

    /** Writes where Body ended up, and its velocities, into its entity, editing only what changed */
    void WriteBody(FBody& Body);

    /** Where Entity is after the step; OutLocal, when given, gets its place on its parent */
    [[nodiscard]] FTransform ComputeNewWorld(FEntity Entity, FTransform* OutLocal) const;

    /** Reads the contacts and sensor events of the step */
    void ReadEvents();

    /** Reads the bodies that began or stopped touching in the step */
    void ReadContactEvents();

    /** Reads the sensors that a body went into or left in the step */
    void ReadSensorEvents();

    /** Ends each forgotten pair whose shapes did not begin touching again */
    void EndForgottenTouches();

    /** Draws the recent contacts and the velocities, when the world's debug drawing shows them */
    void DrawDebug(MWorld& World);

    /** The body of Entity, or null */
    [[nodiscard]] const FBody* FindBody(FEntity Entity) const;
    [[nodiscard]] FBody* FindBody(FEntity Entity);

    /** The first hit of Proxy swept from From to To, or of a ray when Proxy is null */
    [[nodiscard]] TOptional<FHit3D> CastProxy(
        const FVector& From, const FVector& To, const struct b3ShapeProxy* Proxy, FEntity Ignored, uint64 Layers) const;

    /** Each entity whose shapes overlap Proxy placed at Center, once, on the layers in Layers */
    [[nodiscard]] TArray<FEntity> OverlapProxy(
        const FVector& Center, const struct b3ShapeProxy& Proxy, uint64 Layers) const;

    /** The entity of the body that the stored shape id ShapeId belongs to, or an invalid handle */
    [[nodiscard]] FEntity FindShapeEntity(uint64 ShapeId) const;

    /** The entity of the body with the stored body id BodyId, or an invalid handle */
    [[nodiscard]] FEntity FindBodyEntity(uint64 BodyId) const;

    /** Counts one touching pair of shapes of A and B; true when A and B began or stopped touching */
    bool SetTouching(FEntity A, FEntity B, bool bTouching);

    /** Fires the touch events of the entities whose touches began or ended in the step */
    void FireEvents(MWorld& World);

    /** Fires Entity's touch begin event with Touch, if it has one */
    static void FireTouchBegin(MWorld& World, FEntity Entity, const FTouch3D& Touch);

    /** Fires Entity's touch end event with Other, when it has one and Other is still there */
    static void FireTouchEnd(MWorld& World, FEntity Entity, FEntity Other);

    /** Makes the shapes again of the bodies whose mesh the loader has a new copy of */
    void ReloadCollisions();

    /** Adds the shapes of Body's mesh collision as Shape describes them */
    void MakeMeshShapes(FBody& Body, const struct b3ShapeDef& Shape);

    /** Adds Hull to Body at the entity's scale, as Shape describes it; logs when the scale flattens it */
    static void AddHullShape(const FBody& Body, const struct b3HullData* Hull, const struct b3ShapeDef& Shape);

    /** The bit of the layer Layer; a new name gets the next free bit, else Default's */
    uint64 AddLayer(FStringView Layer);

    /** True when A and B make the same shapes: only the material may differ */
    [[nodiscard]] static bool HasSameGeometry(
        const TOptional<CCollider3DComponent>& A, const TOptional<CCollider3DComponent>& B);

    /** True when A and B make the same joint: only a hinge's motor and limits may differ */
    [[nodiscard]] static bool HasSameJoint(const CJoint3DComponent& A, const CJoint3DComponent& B);

    /** True when Entity should have a body: it is placed and has a body or a collider */
    [[nodiscard]] static bool WantsBody(FEntity Entity);

private: // Variables
    /** The job system that runs Box3D's tasks, or null to run them on the calling thread */
    class MJobSystem* Jobs = nullptr;

    /** Box3D's tasks of the current step, until Box3D finishes them */
    TArray<TUniquePtr<struct FJobHandle>> Tasks;

    /** True while Box3D's tasks go to the workers; else each runs at once */
    bool bSplitsStep = false;

    /** The physics world, as a stored id */
    uint32 WorldId = 0;

    /** The bodies; the last one takes the place of a removed one */
    TArray<FBody> Bodies;

    /** The world's change list of entities with changed physics data; none before first update */
    int32 Changes = IndexNone;

    /** How many entities with a body, or that had one, the last take took */
    int32 TakenCount = 0;

    /** The entities whose joints the next take looks at */
    TArray<FEntity> JointsToTake;

    /** The entities whose Joint 3D waits for its other entity's body; taken again when a body is made */
    TArray<FEntity> WaitingJoints;

    /** The kinematic bodies sent to a place in this step */
    TArray<FEntity> Targeted;

    /** The impulses and forces that wait for the next step, in the order they were added */
    TArray<FPush> Pushes;

    /** Where each entity's body is in Bodies, by the entity's number */
    TMap<uint32, int32> BodyIndices;

    /** The contacts that began in the last step */
    TArray<FContact3D> Contacts;

    /** The pairs that touch now, in the order they began to */
    TArray<FTouch> Touching;

    /** The pairs that stopped touching in the last step */
    TArray<FTouch> Ended;

    /** The gravity the physics world has, in centimeters per second squared */
    FVector Gravity;

    /** The speed limit the physics world has, in centimeters per second; 0 before the first take */
    float MaxSpeed = 0.0f;

    /** Where the engine's origin is in the physics world, in meters */
    FDoubleVector Origin;

    /** True once a height field was destroyed, until the images no field uses are let go */
    bool bHeightFieldsDestroyed = false;

    /** The mesh collision and image heights that colliders use */
    TUniquePtr<MCollisions> Collisions;

    /** The names of the collider layers, each at its bit's place; the first is Default */
    TArray<FString> LayerNames;
};
