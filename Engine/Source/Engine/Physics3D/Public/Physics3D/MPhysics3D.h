#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Meshes/Data/FMeshData.h"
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
//     MPhysics3D::RegisterSubsystem(Types, &Jobs, &Loader, &Debug);
//
//     // In a behavior
//     const MPhysics3D* Physics = World.GetSubsystem<MPhysics3D>();    // null until the first body or collider
//     if (const TOptional<FHit3D> Hit = Physics->CastRay(Eye, Eye + Forward * 10000.0f, GetEntity()))
//     {
//         ... Hit->Entity, Hit->Point ...
//     }
class MPhysics3D final : public MSubsystem
{
public: // Functions
    /** Registers the physics' components and scene settings with Types */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem with Types, which worlds and the editor's worlds make with their first Body 3D or Collider 3D, shaping the colliders from the meshes and images of Loader; with Debug, also its debug drawing. Jobs, when set, splits each world's physics over threads */
    static void RegisterSubsystem(class MComponentRegistry& Types, class MJobSystem* InJobs, class MAssetLoader* InLoader, class MDebugDraw* InDebug);

    /**
     * A physics world with no bodies yet. With Jobs, Box3D splits its work over the job
     * system's threads; the results do not depend on how many there are. Loader reads the
     * meshes of Mesh colliders and the images of height fields; without it, those colliders
     * have no shape
     */
    explicit MPhysics3D(class MJobSystem* InJobs = nullptr, class MAssetLoader* InLoader = nullptr);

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
    [[nodiscard]] TOptional<FHit3D> CastRay(const FVector& From, const FVector& To, MEntity Ignored = {}, uint64 Layers = AllLayers) const;

    /** The first collider on one of Layers that a ball of Radius meets on its way from From to To, in centimeters, leaving out sensors and the colliders of Ignored */
    [[nodiscard]] TOptional<FHit3D> CastSphere(const FVector& From, const FVector& To, float Radius, MEntity Ignored = {}, uint64 Layers = AllLayers) const;

    /** The entities whose colliders on one of Layers overlap a ball of Radius around Center, in centimeters, leaving out sensors */
    [[nodiscard]] TArray<MEntity> OverlapSphere(const FVector& Center, float Radius, uint64 Layers = AllLayers) const;

    /** The entities whose colliders on one of Layers overlap a box of Size around Center, turned by Rotation, in centimeters, leaving out sensors */
    [[nodiscard]] TArray<MEntity> OverlapBox(const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers = AllLayers) const;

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
     * Moves the engine's origin by Offset, in centimeters, for a world whose entities move by
     * -Offset together, so the places near the camera stay small numbers. The bodies keep their
     * places, velocities and touches; nothing teleports
     */
    void ShiftOrigin(const FVector& Offset);

    /** Follows the world's origin when it moves */
    void OnOriginShifted([[maybe_unused]] MWorld& World, const FVector& Offset) override { ShiftOrigin(Offset); }

    /** How many bodies there are now */
    [[nodiscard]] int32 GetBodyCount() const { return Bodies.Num(); }

    /** How many entities with a body, or that had one, the last step took because their transform, body, collider, wheel or joint changed; 0 for a world at rest */
    [[nodiscard]] int32 GetTakenCount() const { return TakenCount; }

    /** Every collider layer, for casts and overlaps */
    static constexpr uint64 AllLayers = ~uint64{0};

    /** How many collider layers there can be: one per bit of a mask */
    static constexpr int32 MaxLayers = 64;

    /** How many substeps each step takes: more is steadier for stacks and fast bodies, and costs more */
    static constexpr int32 SubStepCount = 4;

    /** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
    static constexpr float CentimetersPerMeter = 100.0f;

private: // Types
    /** A mesh asset whose collision a collider uses, and the part of it the entity draws */
    struct FMeshKey
    {
        /** The mesh asset */
        FAssetId Id{};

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
        FMeshKey MeshKey{};

        /** The world transform that the physics last took or wrote; its scale is the one a mesh's collision follows */
        FTransform Transform;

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

    /** A contact that began a short time ago, still drawn */
    struct FRecentContact
    {
        /** Where and which way */
        FContact3D Contact;

        /** Seconds before it stops being drawn */
        float TimeLeft = 0.0f;
    };

    /** A piece of the collision that a mesh's art gives, in the mesh's space */
    struct FCollisionPiece
    {
        /** The convex hull, in meters; null for a ball or a capsule. Owned by the collision it belongs to */
        struct b3HullData* Hull = nullptr;

        /** The centers of a capsule's two ends, in centimeters; the same point for a ball */
        FVector Start;
        FVector End;

        /** The radius of a ball or a capsule, in centimeters */
        float Radius = 0.0f;
    };

    /** The collision a mesh asset gives, made once for every collider that uses the mesh. It owns its hulls and triangles, so it moves but is not copied */
    struct FAssetCollision
    {
        /** The parts, as bits of Wanted and Built */
        static constexpr uint8 PiecesPart = 1;
        static constexpr uint8 HullPart = 2;
        static constexpr uint8 TrianglesPart = 4;

        /** The value of Part when the mesh has no part of the key's name */
        static constexpr int32 MissingPart = -2;

        FAssetCollision() = default;

        /** Takes Other's hulls and triangles, leaving it none */
        FAssetCollision(FAssetCollision&& Other) noexcept;
        FAssetCollision& operator=(FAssetCollision&& Other) noexcept;

        FAssetCollision(const FAssetCollision&) = delete;
        FAssetCollision& operator=(const FAssetCollision&) = delete;

        /** Destroys the hulls and triangles */
        ~FAssetCollision();

        /** The mesh asset and the part */
        FMeshKey Key;

        /** The part among the mesh's, -1 for the body, or MissingPart; set when it is built */
        int32 Part = -1;

        /** The copy of the mesh it was made from, held so it stays loaded; a new copy from the loader makes it again */
        TSharedPtr<const FMeshData> Mesh;

        /** The pieces the art gives, from its collision nodes; empty when it gives none */
        TArray<FCollisionPiece> Pieces;

        /** One hull around the full mesh's body or part, in meters, for a body that moves when the art gives no pieces; made when asked for */
        struct b3HullData* Hull = nullptr;

        /** The full mesh's triangles of the body or part, in meters, for a static body when the art gives no pieces; made when asked for */
        struct b3MeshData* Triangles = nullptr;

        /** The parts bodies asked for, as bits: the pieces always, the hull and the triangles once a body needs them */
        uint8 Wanted = PiecesPart;

        /** The parts made or tried, as bits, so a mesh that makes none is not tried again; every part once the art gives pieces */
        uint8 Built = 0;
    };

    /** A mesh collision a take asks for, with the first entity that asked, to name in a report */
    struct FWantedCollision
    {
        /** The mesh's collision */
        FAssetCollision* Collision = nullptr;

        /** The first entity that asked for it */
        MEntity Entity;
    };

    /** A touching pair, and how many of their shapes touch */
    struct FTouch
    {
        /** True when the pair is A and B, in either order */
        [[nodiscard]] bool IsPair(MEntity InA, MEntity InB) const { return (A == InA && B == InB) || (A == InB && B == InA); }

        /** The two entities, in the order they began to touch */
        MEntity A;
        MEntity B;

        /** How many pairs of their shapes touch: a body of several shapes touches once */
        int32 ShapePairs = 0;
    };

private: // Functions
    // The debug drawing reads the collision the physics made, which stays private
    friend class FPhysics3DDebug;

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
    void ChangeBody(FBody& Body, const FBody3DComponent* Settings, const TOptional<FCollider3DComponent>& NewCollider, const FVector& Scale);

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
    [[nodiscard]] struct b3ShapeDef GetShapeDef(FBody& Body, const FCollider3DComponent& Collider, const FAssetCollision* Collision);

    /** Adds the height field of Collider's image to Body, as Shape describes it; reports an image that cannot be one */
    void MakeHeightFieldShape(FBody& Body, const FCollider3DComponent& Collider, const struct b3ShapeDef& Shape);

    /** Gives Body the mass of its shapes, once they are all made; a dynamic body too heavy for Box3D is made lighter first */
    static void ApplyMass(FBody& Body);

    /** Makes the shapes of Body lighter, all by one factor, when as a dynamic body their rotational inertia would overflow Box3D's single precision, and warns once for the body */
    static void LimitInertia(FBody& Body);

    /** Destroys Body's physics body, its joints and height field, and forgets what it touched; the entities joined to it take their joints again */
    void DestroyBody(FBody& Body);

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
    void DrawDebug(MWorld& World, float FixedDeltaTime);

    /** The body of Entity, or null */
    [[nodiscard]] const FBody* FindBody(MEntity Entity) const;
    [[nodiscard]] FBody* FindBody(MEntity Entity);

    /** The first hit of Proxy swept from From to To, or of a ray when Proxy is null, leaving out Ignored's body and the layers not in Layers */
    [[nodiscard]] TOptional<FHit3D> CastProxy(const FVector& From, const FVector& To, const struct b3ShapeProxy* Proxy, MEntity Ignored, uint64 Layers) const;

    /** Each entity whose shapes overlap Proxy placed at Center, once, on the layers in Layers */
    [[nodiscard]] TArray<MEntity> OverlapProxy(const FVector& Center, const struct b3ShapeProxy& Proxy, uint64 Layers) const;

    /** The entity of the body that the stored shape id ShapeId belongs to, or an invalid handle */
    [[nodiscard]] MEntity FindShapeEntity(uint64 ShapeId) const;

    /** The entity of the body with the stored body id BodyId, or an invalid handle */
    [[nodiscard]] MEntity FindBodyEntity(uint64 BodyId) const;

    /** Counts one pair of shapes of A and B that began or stopped touching; returns true when A and B began or stopped touching as a whole. A pair that stops touching is kept in Ended */
    bool SetTouching(MEntity A, MEntity B, bool bTouching);

    /** Fires the touch events of the entities whose touches began or ended in the step */
    void FireEvents(MWorld& World);

    /** The heights of the image Id for Entity's collider, held so they stay loaded; null when it cannot be read */
    [[nodiscard]] const FGrayImage* FindHeightMap(FAssetId Id, MEntity Entity);

    /** Stops holding the height images that no height field uses anymore, once one was destroyed, so images made in code for a while are freed */
    void ReleaseHeightMaps();

    /** Readies the collision of the Mesh colliders of Entities before they are taken: reads the meshes not read yet, all at once, and makes their pieces, hulls and triangles on the job system's workers, waiting once */
    void PrepareCollisions(TArrayView<const MEntity> Entities);

    /** The mesh collisions the Mesh colliders of Entities ask for and lack, each once */
    [[nodiscard]] TArray<FWantedCollision> FindWantedCollisions(TArrayView<const MEntity> Entities);

    /** Reads the meshes of Wanted not read yet, side by side on the loader's workers; reports and forgets those that cannot be read */
    [[nodiscard]] TArray<FAssetCollision*> LoadCollisionMeshes(TArrayView<const FWantedCollision> Wanted);

    /** Makes what Built lack, each on a worker, and returns once all are made */
    void BuildCollisions(TArrayView<FAssetCollision* const> Built);

    /** Makes the collision again of each mesh the loader has a new copy of, and the shapes of the bodies that use it; looks only when the loader read a mesh since the last look */
    void ReloadCollisions();

    /** Adds the shapes of the mesh Collision to Body, as Shape describes them: the art's pieces, else the triangles for a static body and one hull for any other */
    void MakeMeshShapes(FBody& Body, FAssetCollision& Collision, const struct b3ShapeDef& Shape);

    /** Adds the art's pieces of Collision to Body, as Shape describes them, at the entity's scale */
    static void MakePieceShapes(const FBody& Body, const FAssetCollision& Collision, const struct b3ShapeDef& Shape);

    /** Adds Hull to Body at the entity's scale, as Shape describes it; logs when the scale flattens it */
    static void AddHullShape(const FBody& Body, const struct b3HullData* Hull, const struct b3ShapeDef& Shape);

    /** Makes what Collision lacks: its pieces, then, when the art gives none, the hull and the triangles that bodies asked for. Safe on any thread for different collisions */
    static void BuildCollision(FAssetCollision& Collision);

    /** True when Collision lacks a part that bodies asked for */
    [[nodiscard]] static bool NeedsBuild(const FAssetCollision& Collision) { return (Collision.Wanted & ~Collision.Built) != 0; }

    /** Makes Collision's pieces from its body's or part's collision nodes, each placed by its node in the body's or part's space; logs, naming the mesh, the pieces that cannot be what they say */
    static void MakePieces(FAssetCollision& Collision);

    /** True when the points of the ball or capsule piece Source fit one, in OutPiece placed by Node; a piece that strays is its hull instead */
    [[nodiscard]] static bool FitRoundPiece(const FMeshCollision& Source, const FTransform& Node, FCollisionPiece& OutPiece);

    /** The mesh whose collision Entity's Mesh collider uses: its own Mesh, or else the entity's Static Mesh; with the part the Static Mesh draws when it is the same mesh */
    [[nodiscard]] static FMeshKey GetMeshKey(MEntity Entity, const FCollider3DComponent& Collider);

    /** Logs that the asset or part Key cannot be used for Entity's collider, and Why, a full sentence; once for each asset and part */
    void ReportAsset(FMeshKey Key, MEntity Entity, FStringView Why);

    /** The bit of the layer named Layer for a collider: a name seen for the first time gets the next free bit, and past the last bit shares Default's */
    uint64 AddLayer(FStringView Layer);

    /** True when A and B make the same shapes: only the material may differ */
    [[nodiscard]] static bool HasSameGeometry(const TOptional<FCollider3DComponent>& A, const TOptional<FCollider3DComponent>& B);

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

    /** Reads the meshes and images of colliders, or null; the application owns it */
    class MAssetLoader* Loader = nullptr;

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

    /** Where each entity's body is in Bodies, by the entity's number */
    TMap<uint32, int32> BodyIndices;

    /** The contacts that began in the last step */
    TArray<FContact3D> Contacts;

    /** The pairs that touch now, in the order they began to */
    TArray<FTouch> Touching;

    /** The pairs that stopped touching in the last step */
    TArray<FContact3D> Ended;

    /** The contacts that began a short time ago, for debug drawing */
    TArray<FRecentContact> RecentContacts;

    /** How long a contact stays drawn, in seconds */
    static constexpr float ContactDrawTime = 0.5f;

    /** The gravity the physics world has, in centimeters per second squared */
    FVector Gravity;

    /** Where the engine's origin is in the physics world, in meters along X, Y and Z */
    double Origin[3] = {0.0, 0.0, 0.0};

    /** The heights of the images that height fields use, by asset, held so they stay loaded */
    TMap<FAssetId, TSharedPtr<const FGrayImage>> HeightMaps;

    /** True once a height field was destroyed, until the images no field uses are let go */
    bool bHeightFieldsDestroyed = false;

    /** The collision of the meshes that colliders use, by asset and part */
    TMap<FMeshKey, FAssetCollision> Collisions;

    /** The names of the collider layers, each at its bit's place; the first is Default */
    TArray<FString> LayerNames;

    /** How many meshes the loader had read at the last look for new copies */
    uint32 SeenMeshReads = 0;

    /** The assets and parts that could not be used, each reported once until a new copy of the asset arrives */
    TArray<FMeshKey> FailedAssets;
};
