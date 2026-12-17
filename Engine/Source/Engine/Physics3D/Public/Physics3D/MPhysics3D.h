#pragma once

#include "CoreMinimal.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/Physics3DTypes.h"
#include "World/MWorld.h"

// The 3D physics of a world. Each entity with a Body 3D or a Collider 3D, and a transform, has
// a body, which moves and collides once each fixed step, in the Physics tick group. Before the
// step, the physics takes what gameplay changed since the last one, in place, so bodies keep
// sleeping and touching: a transform sets the body there, or sweeps a kinematic body there over
// the step unless the move is a teleport; a velocity steers it; a switched off entity's body
// leaves the physics world until it is switched on. A Wheel 3D or a Joint 3D joins a body to
// another. After the step, it writes where each moving body ended up, and how fast it goes,
// back into the entity. The physics measures in meters, with world positions in double
// precision, so bodies stay exact far from the origin; ShiftOrigin moves the engine's origin
// under them
//
//     MPhysics3D::RegisterComponents(Types);                  // the module does these at startup
//     MPhysics3D::RegisterSubsystem(Types);
//
//     // In a behavior
//     const MPhysics3D* Physics = World.FindSubsystem<MPhysics3D>();    // null until the first body or collider
//     if (const TOptional<FHit3D> Hit = Physics->CastRay(Eye, Eye + Forward * 10000.0f, GetEntity()))
//     {
//         ... Hit->Entity, Hit->Point ...
//     }
class MPhysics3D final : public MSubsystem
{
public: // Functions
    /** Registers the physics' components and scene settings with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem with Types, which worlds and the editor's worlds make with their first Body 3D or Collider 3D */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** A physics subsystem whose world Initialize makes */
    MPhysics3D();

    /**
     * Makes the physics world, with no bodies yet. With the session's jobs, Box3D splits its work
     * over their threads; the results do not depend on how many there are. The session's loader
     * reads the meshes of Mesh colliders and the images of height fields; without it, those
     * colliders have no shape
     */
    void Initialize(class MSession& Session) override;

    /** Destroys the bodies, the physics world, and the shapes made from assets */
    ~MPhysics3D() override;

    MPhysics3D(const MPhysics3D&) = delete;
    MPhysics3D& operator=(const MPhysics3D&) = delete;

    /** Takes what gameplay changed, steps the bodies, writes where they ended up, then fires the touch events */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** In an editor's world: makes, changes and removes bodies so they follow the scene's entities, without a step, so rays meet what the scene holds */
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    /** The pairs that began to touch in the last step: two bodies, one of them with Body 3D Events, or a sensor and a body that went into it */
    [[nodiscard]] TArrayView<const FContact3D> GetContacts() const { return Contacts; }

    /** True while A and B touch, when one of them has Body 3D Events, or while one of them is a sensor that the other is inside */
    [[nodiscard]] bool IsTouching(MEntity A, MEntity B) const;

    /** The entities that touch Entity now, when it or they have Body 3D Events, or that are inside it when it is a sensor, in the order they began to */
    [[nodiscard]] TArray<MEntity> GetTouching(MEntity Entity) const;

    /** The first collider on one of Layers that the line from From to To meets, in centimeters, leaving out sensors and the colliders of Ignored */
    [[nodiscard]] TOptional<FHit3D> CastRay(
        const FVector& From, const FVector& To, MEntity Ignored = {}, uint64 Layers = AllLayers) const;

    /** The first collider on one of Layers that a ball of Radius meets on its way from From to To, in centimeters, leaving out sensors and the colliders of Ignored */
    [[nodiscard]] TOptional<FHit3D> CastSphere(
        const FVector& From, const FVector& To, float Radius, MEntity Ignored = {}, uint64 Layers = AllLayers) const;

    /** The entities whose colliders on one of Layers overlap a ball of Radius around Center, in centimeters, leaving out sensors */
    [[nodiscard]] TArray<MEntity> OverlapSphere(const FVector& Center, float Radius, uint64 Layers = AllLayers) const;

    /** The entities whose colliders on one of Layers overlap a box of Size around Center, turned by Rotation, in centimeters, leaving out sensors */
    [[nodiscard]] TArray<MEntity> OverlapBox(
        const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers = AllLayers) const;

    /**
     * Pushes Entity's dynamic body once, at its center of mass, as the next step begins, such as a kick: its
     * velocity changes by Impulse over its mass, in kilograms times centimeters per second
     *
     *     Physics->AddImpulse(Crate, Direction * 300.0f * Physics->GetMass(Crate));    // 300 cm/s faster
     */
    void AddImpulse(MEntity Entity, const FVector& Impulse);

    /** Pushes Entity's dynamic body once at Point, in centimeters in the world, which also turns it unless Point is at its center of mass */
    void AddImpulseAt(MEntity Entity, const FVector& Impulse, const FVector& Point);

    /** Pushes Entity's dynamic body through the next step, at its center of mass, such as an engine: in kilograms times centimeters per second squared. Call it in each fixed step the push lasts */
    void AddForce(MEntity Entity, const FVector& Force);

    /** Pushes Entity's dynamic body through the next step at Point, in centimeters in the world, which also turns it unless Point is at its center of mass */
    void AddForceAt(MEntity Entity, const FVector& Force, const FVector& Point);

    /**
     * Where a character ends up when it moves as Move says for DeltaTime, in seconds: it slides along
     * walls, walks over steps and slopes, and stands on the ground. It changes nothing: the caller
     * moves the character there
     */
    [[nodiscard]] FCharacterMoved3D MoveCharacter(const FCharacterMove3D& Move, float DeltaTime) const;

    /**
     * The bit of the collider layer named Layer, for the Layers of casts and overlaps; 0 for a
     * name no collider has used yet. Each name gets the next free bit when a collider first uses
     * it, up to 64
     *
     *     const uint64 Solid = MPhysics3D::AllLayers & ~Physics->GetLayerMask("Vehicle");
     */
    [[nodiscard]] uint64 GetLayerMask(FStringView Layer) const;

    /** How fast the wheel Wheel turns on its parent, in degrees per second; 0 when it is not a wheel there */
    [[nodiscard]] float GetWheelSpinSpeed(MEntity Wheel) const;

    /** How many shapes Entity's body has: one for most colliders, one per piece for a mesh's collision; 0 without a body */
    [[nodiscard]] int32 GetShapeCount(MEntity Entity) const;

    /** How heavy Entity's body is, in kilograms, from its shapes and their density; 0 for a static body, or without one */
    [[nodiscard]] float GetMass(MEntity Entity) const;

    /**
     * Moves the engine's origin by Offset, in centimeters, as the world's entities move by
     * -Offset together, so the places near the camera stay small numbers. The bodies keep their
     * places, velocities and touches; nothing teleports
     */
    void OnOriginShifted(MWorld&, const FVector& Offset) override;

    /** Adds to Out the lines of each 3D collider and joint of World that Debug shows */
    void AddDebugShapes(MWorld& World, const class MDebugDraw& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** Entity's body, as a stored id, to read the shapes it has; 0 without one */
    [[nodiscard]] uint64 FindBodyId(MEntity Entity) const;

    /** True when Entity's Mesh collider collides on the pieces its mesh's art gives, rather than on shapes made from the full mesh */
    [[nodiscard]] bool HasArtCollision(MEntity Entity) const;

    /** The heights of the image Id while a height field uses them; null otherwise */
    [[nodiscard]] const struct FGrayImage* FindHeightMap(FAssetId Id) const;

    /** How many bodies there are now */
    [[nodiscard]] int32 GetBodyCount() const { return Bodies.Num(); }

    /** How many entities with a body, or that had one, the last step took because their transform, body, collider, wheel or joint changed; 0 for a world at rest */
    [[nodiscard]] int32 GetTakenCount() const { return TakenCount; }

    /**
     * Collider as the physics builds it on an entity of world scale Scale: the offset, a box's or a
     * height field's size and a height field's heights take each axis; a ball's radius takes the
     * smallest axis, a capsule's the smaller of X and Y and its height Z. A Mesh collider is returned
     * as it is
     */
    [[nodiscard]] static FCollider3DComponent GetScaledCollider(
        const FCollider3DComponent& Collider, const FVector& Scale);

    /** Every collider layer, for casts and overlaps */
    static constexpr uint64 AllLayers = ~uint64{0};

    /** How many collider layers there can be: one per bit of a mask */
    static constexpr int32 MaxLayers = 64;

    /** How many substeps each step takes: more is steadier for stacks and fast bodies, and costs more */
    static constexpr int32 SubStepCount = 4;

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
        MEntity Entity;

        /** The physics body, as a stored id */
        uint64 BodyId = 0;

        /** The wheel joint to the parent's body, and that body, as stored ids; 0 without one */
        uint64 WheelJointId = 0;
        uint64 WheelParentId = 0;

        /** The Joint 3D's joint, and the body it holds on to, as stored ids; 0 without one, and the body 0 for the world */
        uint64 JointId = 0;
        uint64 JointOtherId = 0;

        /** The static body a joint to the world holds on to, as a stored id; 0 without one */
        uint64 AnchorId = 0;

        /** The settings the body has now, to notice when they change, with the velocities the physics last took or wrote; the collider with the entity's scale in its numbers */
        TOptional<FBody3DComponent> Settings;
        TOptional<FCollider3DComponent> Collider;

        /** The wheel settings the joint was made with */
        TOptional<FWheel3DComponent> Wheel;

        /** The Joint 3D settings the joint was made with */
        TOptional<FJoint3DComponent> Joint;

        /** The mesh and part whose collision a Mesh collider's shapes come from; none for other shapes */
        FMeshKey MeshKey;

        /** The world transform that the physics last took or wrote; its scale is the one a mesh's collision follows */
        FTransform Transform;

        /** How many teleports of the entity the physics has taken, so one that a small move follows still sets the body there */
        uint32 Teleports = 0;

        /** A height field's heights, which its shape uses until the body is destroyed; owned */
        struct b3HeightFieldData* HeightField = nullptr;

        /** How many times a static body was moved, to warn once about one that moves again and again */
        int32 StaticMoves = 0;

        /** True once an uneven scale was reported on the body's round shapes: a ball, a capsule or a mesh's round pieces */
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
        MEntity Entity;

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
        [[nodiscard]] bool IsPair(MEntity InA, MEntity InB) const
        {
            return (A == InA && B == InB) || (A == InB && B == InA);
        }

        /** The two entities, in the order they began to touch */
        MEntity A;
        MEntity B;

        /** How many pairs of their shapes touch: a body of several shapes touches once */
        int32 ShapePairs = 0;
    };

private: // Functions
    /** Makes the Box3D world, which splits its step over Jobs when they have workers */
    void MakePhysicsWorld();

    /** Makes, changes and removes bodies so they follow the entities, and passes on what gameplay changed; StepTime is the coming step's length, or 0 when no step comes */
    void TakeFromEntities(MWorld& World, float StepTime);

    /** Takes Entity, whose transform, body, collider, wheel or joint changed: makes, changes, switches or destroys its body, and passes on what gameplay changed; StepTime is the coming step's length, or 0 when no step comes and every move is set at once */
    void TakeEntity(MEntity Entity, float StepTime);

    /** The body of Entity, made when Index is null, else the one at Index, changed to follow the entity */
    FBody& MakeOrChangeBody(MEntity Entity, const int32* Index);

    /** Takes Body out of the physics world while its entity is switched off, and puts it back once it is on */
    void TakeEnabled(FBody& Body);

    /** Moves Body to Transform, set there or, for a kinematic body over a step of StepTime, swept there */
    void TakeTransform(FBody& Body, const struct FTransformComponent& Transform, float StepTime);

    /** Changes Body in place to follow Settings, NewCollider (with Scale in it) and the entity's Scale, each only when it changed: new shapes only when their geometry changed */
    void ChangeBody(FBody& Body, const FBody3DComponent* Settings, const TOptional<FCollider3DComponent>& NewCollider,
        const FVector& Scale);

    /** Destroys Body's shapes and makes them again from its collider, on the same body */
    void RemakeShapes(FBody& Body);

    /** Sets the density, friction, restitution and layer of NewCollider on Body's shapes, each where it changed */
    void ChangeMaterial(FBody& Body, const FCollider3DComponent& NewCollider);

    /** Counts Entity's touching pairs again from zero, after its shapes changed or left: a pair whose shapes touch again after the next step goes on without events, any other ends */
    void ForgetTouches(MEntity Entity);

    /** Destroys the body at Index in Bodies, and moves the last body into its place */
    void RemoveBody(int32 Index);

    /** Makes the body of Body.Entity at WorldTransform, with its settings and collider */
    void MakeBody(FBody& Body, const FTransform& WorldTransform);

    /** Adds the shape of Collider to the body Body, from the stored body id; ApplyMass then gives the body its mass */
    void MakeShape(FBody& Body, const FCollider3DComponent& Collider);

    /** The shape definition of Collider on Body: its material, layer and events, and a warning once when the scale stretches it */
    [[nodiscard]] struct b3ShapeDef GetShapeDef(FBody& Body, const FCollider3DComponent& Collider, bool bRoundPieces);

    /** Adds the height field of Collider's image to Body, as Shape describes it; reports an image that cannot be one */
    void MakeHeightFieldShape(FBody& Body, const FCollider3DComponent& Collider, const struct b3ShapeDef& Shape);

    /** Gives Body the mass of its shapes, once they are all made; a dynamic body too heavy for Box3D is made lighter first */
    static void ApplyMass(FBody& Body);

    /** Makes the shapes of Body lighter, all by one factor, when as a dynamic body their rotational inertia would overflow Box3D's single precision, and warns once for the body */
    static void LimitInertia(FBody& Body);

    /** Destroys Body's physics body, its joints and height field, and forgets what it touched; the entities joined to it take their joints again */
    void DestroyBody(FBody& Body);

    /** Destroys Body's height field, when it has one */
    void DestroyHeightField(FBody& Body);

    /** Makes, changes and removes the wheel joints and Joint 3D joints of the entities the take took or touched, so they follow the entities and the bodies they hold on to */
    void TakeJoints();

    /** Makes, changes or removes Body's wheel joint to its parent's body */
    void TakeWheel(FBody& Body);

    /** Makes, changes or removes Body's Joint 3D joint to the other body, or to an anchor in the world */
    void TakeJoint(FBody& Body);

    /** True when Body's Joint holds on to a body, in OutOtherId: the one Other names, else the parent's, else 0 for an anchor in the world */
    bool FindJointOther(FBody& Body, const FJoint3DComponent& Joint, uint64& OutOtherId);

    /** Makes Body's Joint to the body OtherId, or to a new anchor in the world when it is 0 */
    void MakeJoint(FBody& Body, const FJoint3DComponent& Joint, uint64 OtherId);

    /** Destroys Body's wheel joint */
    void DestroyWheel(FBody& Body);

    /** Destroys Body's Joint 3D joint and its anchor */
    void DestroyJoint(FBody& Body);

    /** Keeps an impulse or a force on Entity's body, at Point or at its center of mass, for the next step */
    void AddPush(MEntity Entity, const FVector& Amount, const TOptional<FVector>& Point, bool bForce);

    /** Gives the bodies the impulses and forces that waited for this step */
    void ApplyPushes();

    /** Writes where each body that moved ended up, and its velocities, into its entity; kinematic bodies sent to a place go on at their own velocities */
    void WriteToEntities();

    /** The indices of the bodies the step moved on their own, each marked as moved */
    [[nodiscard]] TArray<int32> FindMovedBodies();

    /** Writes where Body ended up, and its velocities, into its entity, editing only what changed */
    void WriteBody(FBody& Body);

    /** Where Entity is after the step, as the world will compute it, and in OutLocal, when given, its place on its parent: a body that the step moved is where it was left, anything else keeps its place on its parent */
    [[nodiscard]] FTransform ComputeNewWorld(MEntity Entity, FTransform* OutLocal) const;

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
    [[nodiscard]] const FBody* FindBody(MEntity Entity) const;
    [[nodiscard]] FBody* FindBody(MEntity Entity);

    /** The first hit of Proxy swept from From to To, or of a ray when Proxy is null, leaving out Ignored's body and the layers not in Layers */
    [[nodiscard]] TOptional<FHit3D> CastProxy(
        const FVector& From, const FVector& To, const struct b3ShapeProxy* Proxy, MEntity Ignored, uint64 Layers) const;

    /** Each entity whose shapes overlap Proxy placed at Center, once, on the layers in Layers */
    [[nodiscard]] TArray<MEntity> OverlapProxy(
        const FVector& Center, const struct b3ShapeProxy& Proxy, uint64 Layers) const;

    /** The entity of the body that the stored shape id ShapeId belongs to, or an invalid handle */
    [[nodiscard]] MEntity FindShapeEntity(uint64 ShapeId) const;

    /** The entity of the body with the stored body id BodyId, or an invalid handle */
    [[nodiscard]] MEntity FindBodyEntity(uint64 BodyId) const;

    /** Counts one pair of shapes of A and B that began or stopped touching; returns true when A and B began or stopped touching as a whole. A pair that stops touching is kept in Ended */
    bool SetTouching(MEntity A, MEntity B, bool bTouching);

    /** Fires the touch events of the entities whose touches began or ended in the step */
    void FireEvents(MWorld& World);

    /** Fires Entity's touch begin event with Touch, when it has one and the other entity is still there */
    static void FireTouchBegin(MWorld& World, MEntity Entity, const FTouch3D& Touch);

    /** Fires Entity's touch end event with Other, when it has one and Other is still there */
    static void FireTouchEnd(MWorld& World, MEntity Entity, MEntity Other);

    /** Makes the shapes again of the bodies whose mesh the loader has a new copy of */
    void ReloadCollisions();

    /** Adds the shapes of Body's mesh collision to Body, as Shape describes them: the art's pieces, else the triangles for a static body and one hull for any other */
    void MakeMeshShapes(FBody& Body, const struct b3ShapeDef& Shape);

    /** Adds Hull to Body at the entity's scale, as Shape describes it; logs when the scale flattens it */
    static void AddHullShape(const FBody& Body, const struct b3HullData* Hull, const struct b3ShapeDef& Shape);

    /** The bit of the layer named Layer for a collider: a name seen for the first time gets the next free bit, and past the last bit shares Default's */
    uint64 AddLayer(FStringView Layer);

    /** True when A and B make the same shapes: only the material may differ */
    [[nodiscard]] static bool HasSameGeometry(
        const TOptional<FCollider3DComponent>& A, const TOptional<FCollider3DComponent>& B);

    /** True when A and B make the same joint: everything but the motor's speed and torque and the steering angle is the same */
    [[nodiscard]] static bool HasSameJoint(const FWheel3DComponent& A, const FWheel3DComponent& B);

    /** True when A and B make the same joint: everything but the motor's speed and torque is the same */
    [[nodiscard]] static bool HasSameJoint(const FJoint3DComponent& A, const FJoint3DComponent& B);

    /** True when Entity should have a body, switched on or off: it is there, placed, and has a body or a collider; an editor's world leaves out generated entities but height fields, so its rays meet what the scene saves and the ground made from it */
    [[nodiscard]] static bool WantsBody(MEntity Entity);

private: // Variables
    /** The job system that runs Box3D's tasks, or null to run them on the calling thread */
    class MJobSystem* Jobs = nullptr;

    /** Box3D's tasks of the current step, until Box3D finishes them */
    TArray<TUniquePtr<struct FJobHandle>> Tasks;

    /** The physics world, as a stored id */
    uint32 WorldId = 0;

    /** The bodies; the last one takes the place of a removed one */
    TArray<FBody> Bodies;

    /** The world's change list of the entities whose transform, body, collider, wheel or joint changed, started at the first update; none before */
    int32 Changes = IndexNone;

    /** How many entities with a body, or that had one, the last take took */
    int32 TakenCount = 0;

    /** The entities whose joints the take looks at: those taken with a joint, those joined to a body destroyed, and the wheels and joints on a body made */
    TArray<MEntity> JointsToTake;

    /** The entities whose Joint 3D waits for its other entity's body; taken again when a body is made */
    TArray<MEntity> WaitingJoints;

    /** The kinematic bodies sent to a place in this step */
    TArray<MEntity> Targeted;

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

    /** The collision of the meshes and the heights of the images that colliders use, kept while the physics lives */
    TUniquePtr<MCollisions> Collisions;

    /** The names of the collider layers, each at its bit's place; the first is Default */
    TArray<FString> LayerNames;
};
