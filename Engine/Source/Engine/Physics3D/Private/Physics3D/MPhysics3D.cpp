#include "Physics3D/MPhysics3D.h"

#include "Jobs/MJobSystem.h"
#include "Profiling/Library/FTrace.h"

#include "Assets/MAssetLoader.h"
#include "Components/MComponentRegistry.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Physics3D/Library/FBox3D.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Scenes/Library/FScene.h"

#include <box3d/box3d.h>

#include <cmath>

static constexpr FLogCategory LogPhysics3D{"Physics3D"};

/** The most corners a convex hull keeps; a rounded hull of this many corners stays within Box3D's limit of 255 half edges */
static constexpr int32 MaxHullCorners = 40;

/** The fewest corners a convex hull is tried with, when a hull of more corners has too many edges */
static constexpr int32 MinHullCorners = 8;

/** The shortest capsule, from the center of one end to the other, in centimeters; a shorter one is a sphere */
static constexpr float MinCapsuleLength = 1.0f;

/** How far, as a share of its radius, a point of a ball or capsule piece may lie from the fitted shape before the piece is a hull instead */
static constexpr float RoundTolerance = 0.1f;

/** How close two corners of a mesh's triangles are joined, in meters, so the triangles share their edges */
static constexpr float WeldTolerance = 0.001f;

// The largest determinant of a dynamic body's rotational inertia, in (kg m²)³, that Box3D's single precision holds with room to spare
static constexpr double MaxInertiaDeterminant = 1.0e36;

void MPhysics3D::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FBody3DComponent>();
    Types.Register<FCollider3DComponent>();
    Types.Register<FWheel3DComponent>();
    Types.Register<FJoint3DComponent>();
    Types.RegisterSceneSettings<FPhysics3DSettings>();
}

void MPhysics3D::RegisterSubsystem(MComponentRegistry& Types, MJobSystem* InJobs, MAssetLoader* InLoader, MDebugDraw* InDebug)
{
    if (InDebug != nullptr)
    {
        FPhysics3DDebug::AddCategories(*InDebug);
    }
    Types.RegisterSubsystem<MPhysics3D>({
        .Group = ETickGroup::Physics,
        .UsedWith = {&FReflection::GetStruct<FBody3DComponent>(), &FReflection::GetStruct<FCollider3DComponent>()},
        .bInEditor = true,
        .Create = [InJobs, InLoader]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MPhysics3D>(InJobs, InLoader));
        },
    });
}

MPhysics3D::MPhysics3D(MJobSystem* InJobs, MAssetLoader* InLoader)
    : Jobs(InJobs)
    , Loader(InLoader)
{
    b3WorldDef Definition = b3DefaultWorldDef();
    Definition.gravity = {0.0f, 0.0f, 0.0f};
    Definition.enableContinuous = true;

    // Box3D splits its step into one task per worker; each task runs once, on the job system
    if (Jobs != nullptr && Jobs->GetWorkerCount() > 0)
    {
        Definition.workerCount = static_cast<uint32_t>(Jobs->GetWorkerCount() + 1);
        Definition.userTaskContext = this;
        Definition.enqueueTask = [](b3TaskCallback* Task, void* TaskContext, void* UserContext, const char*) -> void*
        {
            MPhysics3D& Physics = *static_cast<MPhysics3D*>(UserContext);
            TUniquePtr<FJobHandle> Handle = MakeUnique<FJobHandle>(Physics.Jobs->Start(1, 1, [Task, TaskContext](int32, int32, int32)
            {
                Task(TaskContext);
            }));
            Physics.Tasks.Add(MoveTemp(Handle));
            return Physics.Tasks.Last().Get();
        };
        Definition.finishTask = [](void* UserTask, void* UserContext)
        {
            static_cast<MPhysics3D*>(UserContext)->Jobs->Wait(*static_cast<FJobHandle*>(UserTask));
        };
    }
    else
    {
        Definition.workerCount = 1;
    }
    WorldId = b3StoreWorldId(b3CreateWorld(&Definition));
    LayerNames.Add("Default");
}

MPhysics3D::~MPhysics3D()
{
    // The shapes use the height fields and the mesh triangles until the world is gone; the hulls were copied into it
    b3DestroyWorld(b3LoadWorldId(WorldId));
    for (FBody& Body : Bodies)
    {
        if (Body.HeightField != nullptr)
        {
            b3DestroyHeightField(Body.HeightField);
        }
    }
}

void MPhysics3D::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World, FixedDeltaTime);
    ReleaseHeightMaps();
    {
        ENGINE_TRACE_SCOPE("Physics3D.Step");
        b3World_Step(b3LoadWorldId(WorldId), FixedDeltaTime, SubStepCount);
        Tasks.Clear();
        ENGINE_TRACE_COUNTER("Physics3D.Shapes", b3World_GetCounters(b3LoadWorldId(WorldId)).shapeCount);
        ENGINE_TRACE_COUNTER("Physics3D.AwakeBodies", b3World_GetAwakeBodyCount(b3LoadWorldId(WorldId)));
    }
    WriteToEntities();
    ReadEvents();
    DrawDebug(World, FixedDeltaTime);
    FireEvents(World);
}

void MPhysics3D::OnEditUpdate(MWorld& World, float)
{
    TakeFromEntities(World, 0.0f);
    ReleaseHeightMaps();
}

bool MPhysics3D::HasSameJoint(const FWheel3DComponent& A, const FWheel3DComponent& B)
{
    FWheel3DComponent Steered = B;
    Steered.MotorSpeed = A.MotorSpeed;
    Steered.MaxMotorTorque = A.MaxMotorTorque;
    Steered.SteeringAngle = A.SteeringAngle;
    return A == Steered;
}

bool MPhysics3D::HasSameJoint(const FJoint3DComponent& A, const FJoint3DComponent& B)
{
    FJoint3DComponent Driven = B;
    Driven.MotorSpeed = A.MotorSpeed;
    Driven.MaxMotorTorque = A.MaxMotorTorque;
    return A == Driven;
}

bool MPhysics3D::HasSameGeometry(const TOptional<FCollider3DComponent>& A, const TOptional<FCollider3DComponent>& B)
{
    if (!A.IsSet() || !B.IsSet())
    {
        return A.IsSet() == B.IsSet();
    }
    FCollider3DComponent Material = *B;
    Material.Layer = A->Layer;
    Material.Density = A->Density;
    Material.Friction = A->Friction;
    Material.Restitution = A->Restitution;
    return *A == Material;
}

void MPhysics3D::TakeFromEntities(MWorld& World, float StepTime)
{
    ENGINE_TRACE_SCOPE("Physics3D.Take");

    // The scene's gravity
    const FVector WantedGravity = FScene::GetSettings<FPhysics3DSettings>(World).Gravity;
    if (WantedGravity != Gravity)
    {
        Gravity = WantedGravity;
        b3World_SetGravity(b3LoadWorldId(WorldId), FBox3D::ToMeters(Gravity));
    }

    // Only the entities that changed since the last take; the first take lists every one
    if (Changes == IndexNone)
    {
        Changes = World.WatchChanges<FTransformComponent, FBody3DComponent, FCollider3DComponent, FWheel3DComponent, FJoint3DComponent, FStaticMeshComponent, FBody3DEvents>();
    }
    ReloadCollisions();
    const TArray<MEntity> Changed = World.TakeChanges(Changes);
    PrepareCollisions(Changed);
    TakenCount = 0;
    for (const MEntity Entity : Changed)
    {
        TakeEntity(Entity, StepTime);
    }
    ENGINE_TRACE_COUNTER("Physics3D.Taken", TakenCount);
    TakeJoints();
}

bool MPhysics3D::WantsBody(MEntity Entity)
{
    if (!Entity.IsValid() || !Entity.Has<FTransformComponent>() || (!Entity.Has<FBody3DComponent>() && !Entity.Has<FCollider3DComponent>()))
    {
        return false;
    }
    const FCollider3DComponent* const Collider = Entity.Find<FCollider3DComponent>();
    const bool bGround = Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField;
    return Entity.GetWorld()->GetKind() != EWorldKind::Edit || !Entity.Has<FGeneratedComponent>() || bGround;
}

void MPhysics3D::TakeEntity(MEntity Entity, float StepTime)
{
    // An entity that is gone, or no longer has a body or a collider, loses its body; so does a gone entity whose number a new one took
    const int32* Index = BodyIndices.Find(Entity.GetNumber());
    if (Index != nullptr && (Bodies[*Index].Entity != Entity || !WantsBody(Entity)))
    {
        RemoveBody(*Index);
        ++TakenCount;
        Index = nullptr;
    }
    if (!WantsBody(Entity))
    {
        return;
    }
    ++TakenCount;
    const FBody3DComponent* const Settings = Entity.Find<FBody3DComponent>();
    const FCollider3DComponent* const Collider = Entity.Find<FCollider3DComponent>();
    const FTransformComponent& Transform = Entity.Get<FTransformComponent>();
    const FTransform& Placed = Transform.World;
    const bool bWheel = Entity.Has<FWheel3DComponent>();

    // A new entity gets a body; a known one changes its body in place, so it keeps sleeping, touching and its id
    FBody* Body = nullptr;
    if (Index == nullptr)
    {
        BodyIndices.Add(Entity.GetNumber(), Bodies.Num());
        FBody Made;
        Made.Entity = Entity;
        Bodies.Add(MoveTemp(Made));
        Body = &Bodies.Last();
        MakeBody(*Body, Placed);
    }
    else
    {
        // Box3D sets fast turning, which wheels need, only when it makes a body; a height field's body sits at a corner of the field
        Body = &Bodies[*Index];
        const bool bHeightField = (Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField) || (Body->Collider.IsSet() && Body->Collider->Shape == ECollider3DShape::HeightField);
        const TOptional<FCollider3DComponent> NewCollider = Collider != nullptr ? TOptional<FCollider3DComponent>(FBox3D::GetScaledCollider(*Collider, Placed.Scale)) : TOptional<FCollider3DComponent>();
        if (Body->bWheel != bWheel || (bHeightField && !HasSameGeometry(Body->Collider, NewCollider)))
        {
            DestroyBody(*Body);
            MakeBody(*Body, Placed);
        }
        else
        {
            ChangeBody(*Body, Settings, NewCollider, Placed.Scale);
        }

        // A body that starts or stops listening reports touches from new shapes, so it hears those it is in already
        if (Entity.Has<FBody3DEvents>() != Body->bListens)
        {
            Body->bListens = !Body->bListens;
            RemakeShapes(*Body);
        }
    }

    // A wheel or a joint, or one that went away, follows its entity once every body is taken
    if (bWheel || Entity.Has<FJoint3DComponent>() || Body->WheelJointId != 0 || Body->JointId != 0)
    {
        JointsToTake.Add(Entity);
    }

    // A switched off entity keeps its body, out of the physics world until it is switched on again
    const b3BodyId Id = b3LoadBodyId(Body->BodyId);
    if (Entity.IsActive() != Body->bEnabled)
    {
        Body->bEnabled = !Body->bEnabled;
        if (Body->bEnabled)
        {
            b3Body_Enable(Id);
        }
        else
        {
            b3Body_Disable(Id);
            ForgetTouches(Entity);
        }
    }

    // What gameplay changed since the last step: a transform moves the body
    if (Placed.Location != Body->Transform.Location || Placed.Rotation != Body->Transform.Rotation)
    {
        // A kinematic body sweeps to its new place over the step, carrying and pushing what it meets; a teleport, or any other body, is set there
        const b3WorldTransform Where = FBox3D::GetBodyPlacement(Origin, Placed, Body->Collider);
        const b3BodyType Type = b3Body_GetType(Id);
        if (Type == b3_kinematicBody && StepTime > 0.0f && Body->bEnabled && !Transform.bLastMoveTeleported)
        {
            // Box3D skips a move too slow to wake a sleeping body, so the body is woken first and no move is lost
            b3Body_SetAwake(Id, true);
            b3Body_SetTargetTransform(Id, Where, StepTime, true);
            if (!Body->bTargeted)
            {
                Body->bTargeted = true;
                Targeted.Add(Entity);
            }
        }
        else
        {
            if (Type == b3_staticBody && StepTime > 0.0f && ++Body->StaticMoves == 2)
            {
                FLog::Warning(LogPhysics3D, "'{}' has a static body that moves again and again. Give it a Body 3D of type Kinematic, so it carries and pushes what it meets.", Entity.GetName());
            }
            b3Body_SetTransform(Id, Where.p, Where.q);

            // A sleeping body set somewhere else wakes, so it falls from there and its old contacts end
            if (Type != b3_staticBody && Body->bEnabled)
            {
                b3Body_SetAwake(Id, true);
            }
        }
        Body->Transform = Placed;
    }
}

void MPhysics3D::ChangeBody(FBody& Body, const FBody3DComponent* Settings, const TOptional<FCollider3DComponent>& NewCollider, const FVector& Scale)
{
    // Each setting is set only when it changed
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TOptional<FBody3DComponent> NewSettings = Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
    const b3BodyType Type = FBox3D::GetType(NewSettings, NewCollider);
    const b3BodyType OldType = b3Body_GetType(Id);
    if (Type != OldType)
    {
        if (Type == b3_dynamicBody)
        {
            LimitInertia(Body);
        }
        b3Body_SetType(Id, Type);
    }
    const FBody3DComponent Old = Body.Settings.Get(FBody3DComponent{});
    const FBody3DComponent New = NewSettings.Get(FBody3DComponent{});
    if (New.LinearDamping != Old.LinearDamping)
    {
        b3Body_SetLinearDamping(Id, New.LinearDamping);
    }
    if (New.AngularDamping != Old.AngularDamping)
    {
        b3Body_SetAngularDamping(Id, New.AngularDamping);
    }
    if (New.GravityScale != Old.GravityScale)
    {
        b3Body_SetGravityScale(Id, New.GravityScale);
    }
    if (New.bBullet != Old.bBullet)
    {
        b3Body_SetBullet(Id, New.bBullet);
    }
    if (NewSettings.IsSet() && New.Velocity != Old.Velocity)
    {
        b3Body_SetLinearVelocity(Id, FBox3D::ToMeters(New.Velocity));
    }
    if (NewSettings.IsSet() && New.AngularVelocity != Old.AngularVelocity)
    {
        b3Body_SetAngularVelocity(Id, FBox3D::ToRadians(New.AngularVelocity));
    }
    if (New.bFixedRotation != Old.bFixedRotation)
    {
        b3MotionLocks Locks = b3Body_GetMotionLocks(Id);
        Locks.angularX = New.bFixedRotation;
        Locks.angularY = New.bFixedRotation;
        Locks.angularZ = New.bFixedRotation;
        b3Body_SetMotionLocks(Id, Locks);
    }
    Body.Settings = NewSettings;

    // A new shape makes the shapes again, a scaled one included, and so does a mesh's collision at a new scale, from another
    // mesh, or on a body that stops or starts being static, which trades triangles for a hull; the material is set on the shapes there are
    const bool bMesh = NewCollider.IsSet() && NewCollider->Shape == ECollider3DShape::Mesh;
    const FMeshKey MeshKey = bMesh ? GetMeshKey(Body.Entity, *NewCollider) : FMeshKey{};
    const bool bMeshChanged = bMesh && (Body.Transform.Scale != Scale || Body.MeshKey != MeshKey || (OldType == b3_staticBody) != (Type == b3_staticBody));
    if (!HasSameGeometry(Body.Collider, NewCollider) || bMeshChanged)
    {
        Body.Collider = NewCollider;
        Body.Transform.Scale = Scale;
        Body.MeshKey = MeshKey;
        RemakeShapes(Body);
        return;
    }
    Body.Transform.Scale = Scale;
    if (!NewCollider.IsSet() || *NewCollider == *Body.Collider)
    {
        return;
    }
    const TArray<b3ShapeId> Shapes = FBox3D::GetShapes(Id);
    for (const b3ShapeId Shape : Shapes)
    {
        if (NewCollider->Density != Body.Collider->Density)
        {
            b3Shape_SetDensity(Shape, NewCollider->Density, false);
        }
        if (NewCollider->Friction != Body.Collider->Friction)
        {
            b3Shape_SetFriction(Shape, NewCollider->Friction);
        }
        if (NewCollider->Restitution != Body.Collider->Restitution)
        {
            b3Shape_SetRestitution(Shape, NewCollider->Restitution);
        }
        if (NewCollider->Layer != Body.Collider->Layer)
        {
            b3Filter Filter = b3Shape_GetFilter(Shape);
            Filter.categoryBits = AddLayer(NewCollider->Layer);
            b3Shape_SetFilter(Shape, Filter, true);
        }
    }
    if (NewCollider->Density != Body.Collider->Density)
    {
        ApplyMass(Body);
    }
    Body.Collider = NewCollider;
}

void MPhysics3D::RemakeShapes(FBody& Body)
{
    // The old shapes go with what they touched; the body's mass comes from the new ones
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TArray<b3ShapeId> Shapes = FBox3D::GetShapes(Id);
    for (const b3ShapeId Shape : Shapes)
    {
        b3DestroyShape(Shape, false);
    }
    if (Body.HeightField != nullptr)
    {
        b3DestroyHeightField(Body.HeightField);
        Body.HeightField = nullptr;
        bHeightFieldsDestroyed = true;
    }
    ForgetTouches(Body.Entity);
    if (Body.Collider.IsSet())
    {
        MakeShape(Body, *Body.Collider);
    }
    ApplyMass(Body);
}

void MPhysics3D::ForgetTouches(MEntity Entity)
{
    // Box3D reports the old shapes' ends without their bodies, so each pair counts again from the begins of the next step
    for (FTouch& Touch : Touching)
    {
        if (Touch.A == Entity || Touch.B == Entity)
        {
            Touch.ShapePairs = 0;
        }
    }
}

void MPhysics3D::RemoveBody(int32 Index)
{
    DestroyBody(Bodies[Index]);
    BodyIndices.Remove(Bodies[Index].Entity.GetNumber());
    Bodies.RemoveAtSwap(Index);
    if (Index < Bodies.Num())
    {
        BodyIndices.Add(Bodies[Index].Entity.GetNumber(), Index);
    }
}

void MPhysics3D::MakeBody(FBody& Body, const FTransform& WorldTransform)
{
    const FBody3DComponent* const Settings = Body.Entity.Find<FBody3DComponent>();
    const FCollider3DComponent* const Collider = Body.Entity.Find<FCollider3DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
    Body.Collider = Collider != nullptr ? TOptional<FCollider3DComponent>(FBox3D::GetScaledCollider(*Collider, WorldTransform.Scale)) : TOptional<FCollider3DComponent>();
    Body.bWheel = Body.Entity.Has<FWheel3DComponent>();
    Body.bListens = Body.Entity.Has<FBody3DEvents>();
    Body.MeshKey = Collider != nullptr && Collider->Shape == ECollider3DShape::Mesh ? GetMeshKey(Body.Entity, *Collider) : FMeshKey{};
    Body.Transform = WorldTransform;
    if (Settings != nullptr && Settings->Type != EBody3DType::Static && Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField)
    {
        FLog::Warning(LogPhysics3D, "The height field of '{}' is static; it does not move with its Body 3D. Remove the Body 3D, or make it static.", Body.Entity.GetName());
    }

    // The body where the entity is, with its settings; a collider alone is a static body
    b3BodyDef Definition = b3DefaultBodyDef();
    const b3WorldTransform Where = FBox3D::GetBodyPlacement(Origin, WorldTransform, Body.Collider);
    Definition.type = FBox3D::GetType(Body.Settings, Body.Collider);
    Definition.position = Where.p;
    Definition.rotation = Where.q;
    Definition.userData = FBox3D::ToUserData(Body.Entity.GetNumber());
    Definition.allowFastRotation = Body.bWheel;
    if (Settings != nullptr)
    {
        Definition.linearVelocity = FBox3D::ToMeters(Settings->Velocity);
        Definition.angularVelocity = FBox3D::ToRadians(Settings->AngularVelocity);
        Definition.linearDamping = Settings->LinearDamping;
        Definition.angularDamping = Settings->AngularDamping;
        Definition.gravityScale = Settings->GravityScale;
        Definition.isBullet = Settings->bBullet;
        Definition.motionLocks.angularX = Settings->bFixedRotation;
        Definition.motionLocks.angularY = Settings->bFixedRotation;
        Definition.motionLocks.angularZ = Settings->bFixedRotation;
    }
    Body.BodyId = b3StoreBodyId(b3CreateBody(b3LoadWorldId(WorldId), &Definition));
    Body.bEnabled = true;
    if (Body.Collider.IsSet())
    {
        MakeShape(Body, *Body.Collider);
        ApplyMass(Body);
    }

    // The wheels and joints on the entity join its new body, and so may the joints waiting for their other body
    for (const MEntity Child : Body.Entity.GetChildren())
    {
        if (Child.Has<FWheel3DComponent>() || Child.Has<FJoint3DComponent>())
        {
            JointsToTake.Add(Child);
        }
    }
    JointsToTake.Append(WaitingJoints);
    WaitingJoints.SetNum(0);
}

void MPhysics3D::ApplyMass(FBody& Body)
{
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (b3Body_GetType(Id) == b3_dynamicBody)
    {
        LimitInertia(Body);
    }
    b3Body_ApplyMassFromShapes(Id);
}

void MPhysics3D::LimitInertia(FBody& Body)
{
    // The inertia of the shapes about their common center of mass, summed in double precision as Box3D sums it in single
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TArray<b3ShapeId> Shapes = FBox3D::GetShapes(Id);
    TArray<b3MassData> Masses;
    double Mass = 0.0;
    double Center[3]{};
    for (const b3ShapeId Shape : Shapes)
    {
        const b3MassData& Data = Masses.Emplace(b3Shape_ComputeMassData(Shape));
        Mass += Data.mass;
        Center[0] += static_cast<double>(Data.mass) * Data.center.x;
        Center[1] += static_cast<double>(Data.mass) * Data.center.y;
        Center[2] += static_cast<double>(Data.mass) * Data.center.z;
    }
    if (Mass <= 0.0)
    {
        return;
    }
    double Inertia[3][3]{};
    for (const b3MassData& Data : Masses)
    {
        const b3Vec3 Columns[3] = {Data.inertia.cx, Data.inertia.cy, Data.inertia.cz};
        const double Offset[3] = {Data.center.x - Center[0] / Mass, Data.center.y - Center[1] / Mass, Data.center.z - Center[2] / Mass};
        const double Squared = Offset[0] * Offset[0] + Offset[1] * Offset[1] + Offset[2] * Offset[2];
        for (int32 Column = 0; Column < 3; ++Column)
        {
            const double Values[3] = {Columns[Column].x, Columns[Column].y, Columns[Column].z};
            for (int32 Row = 0; Row < 3; ++Row)
            {
                Inertia[Column][Row] += Values[Row] + Data.mass * ((Row == Column ? Squared : 0.0) - Offset[Row] * Offset[Column]);
            }
        }
    }
    const double Determinant = Inertia[0][0] * (Inertia[1][1] * Inertia[2][2] - Inertia[2][1] * Inertia[1][2])
        - Inertia[1][0] * (Inertia[0][1] * Inertia[2][2] - Inertia[2][1] * Inertia[0][2])
        + Inertia[2][0] * (Inertia[0][1] * Inertia[1][2] - Inertia[1][1] * Inertia[0][2]);
    if (Determinant <= MaxInertiaDeterminant)
    {
        return;
    }

    // Inertia grows with density, so its determinant with the cube of it
    const double Factor = std::cbrt(MaxInertiaDeterminant / Determinant);
    for (const b3ShapeId Shape : Shapes)
    {
        b3Shape_SetDensity(Shape, static_cast<float>(b3Shape_GetDensity(Shape) * Factor), false);
    }
    if (!Body.bHeavyWarned)
    {
        Body.bHeavyWarned = true;
        FLog::Warning(LogPhysics3D, "'{}' is too big and heavy for a dynamic body: its density is made {:.3g} times lower, so Box3D can turn it. Make it static or kinematic, or smaller.", Body.Entity.GetName(), 1.0 / Factor);
    }
}

void MPhysics3D::MakeShape(FBody& Body, const FCollider3DComponent& Collider)
{
    // The shapes of a body that listens report what they touch, which costs at scale; every shape but a height field or
    // triangles is noticed by sensors: Box3D cannot test a sensor against them. Each shape is on its layer, and meets every one
    b3ShapeDef Shape = b3DefaultShapeDef();
    Shape.updateBodyMass = false;
    Shape.density = Collider.Density;
    Shape.baseMaterial.friction = Collider.Friction;
    Shape.baseMaterial.restitution = Collider.Restitution;
    Shape.isSensor = Collider.bSensor;
    Shape.enableSensorEvents = Collider.Shape != ECollider3DShape::HeightField;
    Shape.enableContactEvents = Body.bListens && !Collider.bSensor;
    Shape.filter.categoryBits = AddLayer(Collider.Layer);
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    FAssetCollision* const Collision = Collider.Shape == ECollider3DShape::Mesh ? Collisions.Find(Body.MeshKey) : nullptr;
    const bool bRoundPieces = Collision != nullptr && Collision->Pieces.ContainsByPredicate([](const FCollisionPiece& Piece)
    {
        return Piece.Hull == nullptr;
    });
    if (!Body.bStretchWarned && (FBox3D::IsStretched(Collider, Body.Transform.Scale) || (bRoundPieces && FBox3D::IsUneven(Body.Transform.Scale))))
    {
        Body.bStretchWarned = true;
        FLog::Warning(LogPhysics3D, "'{}' scales its round collision unevenly; it stays round, at the smallest scale. Scale it evenly, or use boxes or hulls.", Body.Entity.GetName());
    }
    const b3Vec3 Offset = FBox3D::ToMeters(Collider.Offset);
    const float HalfLength = (Collider.Height * 0.5f - Collider.Radius) / CentimetersPerMeter;

    // A capsule no taller than its width is a ball
    const bool bBall = Collider.Shape == ECollider3DShape::Sphere || (Collider.Shape == ECollider3DShape::Capsule && HalfLength * 2.0f * CentimetersPerMeter < MinCapsuleLength);
    if (bBall)
    {
        const b3Sphere Sphere{.center = Offset, .radius = Collider.Radius / CentimetersPerMeter};
        b3CreateSphereShape(Id, &Shape, &Sphere);
        return;
    }
    switch (Collider.Shape)
    {
        case ECollider3DShape::Sphere:
        {
            // Made as a ball above
            return;
        }
        case ECollider3DShape::Box:
        {
            const FVector Half = Collider.Size * (0.5f / CentimetersPerMeter);
            const b3BoxHull Box = b3MakeOffsetBoxHull(Half.X, Half.Y, Half.Z, Offset);
            b3CreateHullShape(Id, &Shape, &Box.base);
            return;
        }
        case ECollider3DShape::Capsule:
        {
            const b3Capsule Capsule{.center1 = {Offset.x, Offset.y, Offset.z - HalfLength}, .center2 = {Offset.x, Offset.y, Offset.z + HalfLength}, .radius = Collider.Radius / CentimetersPerMeter};
            b3CreateCapsuleShape(Id, &Shape, &Capsule);
            return;
        }
        case ECollider3DShape::Mesh:
        {
            // A mesh that could not be read was reported when the take readied it
            if (Collision != nullptr && Collision->Mesh.IsValid())
            {
                MakeMeshShapes(Body, *Collision, Shape);
            }
            return;
        }
        case ECollider3DShape::HeightField:
        {
            const FGrayImage* const Map = FindHeightMap(Collider.HeightMap, Body.Entity);
            if (Map == nullptr)
            {
                return;
            }
            const float Lowest = Collider.HeightRange.X;
            const float Highest = Collider.HeightRange.Y;
            if (Map->Height < 2 || Map->Width < 2 || Highest <= Lowest)
            {
                ReportAsset({.Id = Collider.HeightMap}, Body.Entity, "A height field needs an image of at least 2 by 2 pixels, and a Height Range whose Y is above its X.");
                return;
            }

            // The field's own x axis runs down the image's rows, toward +X, and its z axis along
            // each row, toward -Y; a row of the field along z is a column of the image
            TArray<float> Heights;
            Heights.SetNum(Map->Height * Map->Width);
            for (int32 Column = 0; Column < Map->Width; ++Column)
            {
                for (int32 Row = 0; Row < Map->Height; ++Row)
                {
                    Heights[Column * Map->Height + Row] = FBox3D::GetHeight(*Map, Row, Column, Collider.HeightRange) / CentimetersPerMeter;
                }
            }
            // Its cells follow the same order, so the image's hole cells are turned the same way
            TArray<uint8> Cells;
            if (Map->HasHoles())
            {
                Cells.SetNum(Map->Holes.Num());
                for (int32 Column = 0; Column < Map->Width - 1; ++Column)
                {
                    for (int32 Row = 0; Row < Map->Height - 1; ++Row)
                    {
                        Cells[Column * (Map->Height - 1) + Row] = Map->IsHole(Column, Row) ? B3_HEIGHT_FIELD_HOLE : 0;
                    }
                }
            }
            const FVector2 Cell{Collider.Size.X / static_cast<float>(Map->Height - 1), Collider.Size.Y / static_cast<float>(Map->Width - 1)};
            b3HeightFieldDef Field{};
            Field.heights = Heights.GetData();
            Field.materialIndices = Cells.IsEmpty() ? nullptr : Cells.GetData();
            Field.scale = {Cell.X / CentimetersPerMeter, 1.0f, Cell.Y / CentimetersPerMeter};
            Field.countX = Map->Height;
            Field.countZ = Map->Width;
            Field.globalMinimumHeight = Lowest / CentimetersPerMeter;
            Field.globalMaximumHeight = Highest / CentimetersPerMeter;
            Body.HeightField = b3CreateHeightField(&Field);
            b3CreateHeightFieldShape(Id, &Shape, Body.HeightField);
            return;
        }
    }
}

void MPhysics3D::DestroyBody(FBody& Body)
{
    // Destroying a body also destroys every joint on it; the entity of each, read from the joint, takes it again
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (b3Body_IsValid(Id))
    {
        TArray<b3JointId> Joints;
        Joints.SetNum(b3Body_GetJointCount(Id));
        b3Body_GetJoints(Id, Joints.GetData(), Joints.Num());
        for (const b3JointId Joint : Joints)
        {
            const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(b3Joint_GetUserData(Joint)));
            if (Index != nullptr)
            {
                JointsToTake.Add(Bodies[*Index].Entity);
            }
        }
        b3DestroyBody(Id);
    }
    if (Body.HeightField != nullptr)
    {
        b3DestroyHeightField(Body.HeightField);
        Body.HeightField = nullptr;
        bHeightFieldsDestroyed = true;
    }
    DestroyWheel(Body);
    DestroyJoint(Body);
    ForgetTouches(Body.Entity);
}

void MPhysics3D::DestroyWheel(FBody& Body)
{
    if (Body.WheelJointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.WheelJointId)))
    {
        b3DestroyJoint(b3LoadJointId(Body.WheelJointId), true);
    }
    Body.WheelJointId = 0;
    Body.WheelParentId = 0;
    Body.Wheel = TOptional<FWheel3DComponent>();
}

void MPhysics3D::DestroyJoint(FBody& Body)
{
    if (Body.JointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.JointId)))
    {
        b3DestroyJoint(b3LoadJointId(Body.JointId), true);
    }
    if (Body.AnchorId != 0 && b3Body_IsValid(b3LoadBodyId(Body.AnchorId)))
    {
        b3DestroyBody(b3LoadBodyId(Body.AnchorId));
    }
    Body.JointId = 0;
    Body.JointOtherId = 0;
    Body.AnchorId = 0;
    Body.Joint = TOptional<FJoint3DComponent>();
}

void MPhysics3D::TakeJoints()
{
    for (const MEntity Entity : JointsToTake)
    {
        if (FBody* const Body = FindBody(Entity))
        {
            TakeWheel(*Body);
            TakeJoint(*Body);
        }
    }
    JointsToTake.SetNum(0);
}

void MPhysics3D::TakeWheel(FBody& Body)
{
    const FWheel3DComponent* const Wheel = Body.Entity.Find<FWheel3DComponent>();
    const FBody* const Parent = FindBody(Body.Entity.GetParent());
    const bool bWanted = Wheel != nullptr && Parent != nullptr && b3Body_GetShapeCount(b3LoadBodyId(Body.BodyId)) > 0 && Body.Settings.IsSet() && Body.Settings->Type == EBody3DType::Dynamic;
    const b3JointId Joint = b3LoadJointId(Body.WheelJointId);
    const bool bAlive = Body.WheelJointId != 0 && b3Joint_IsValid(Joint);
    const float Travel = bWanted && Wheel->SuspensionFrequency > 0.0f ? Wheel->SuspensionTravel / CentimetersPerMeter : 0.0f;
    const float MaxSteering = bWanted ? FMath::DegreesToRadians(Wheel->MaxSteeringAngle) : 0.0f;
    const float Steering = bWanted ? FMath::Clamp(FMath::DegreesToRadians(Wheel->SteeringAngle), -MaxSteering, MaxSteering) : 0.0f;
    if (bAlive && bWanted && Body.WheelParentId == Parent->BodyId && HasSameJoint(*Body.Wheel, *Wheel))
    {
        // Only what gameplay drives with changed
        if (Wheel->MotorSpeed != Body.Wheel->MotorSpeed)
        {
            b3WheelJoint_SetSpinMotorSpeed(Joint, FMath::DegreesToRadians(Wheel->MotorSpeed));
            b3Joint_WakeBodies(Joint);
        }
        if (Wheel->MaxMotorTorque != Body.Wheel->MaxMotorTorque)
        {
            b3WheelJoint_EnableSpinMotor(Joint, Wheel->MaxMotorTorque > 0.0f);
            b3WheelJoint_SetMaxSpinTorque(Joint, Wheel->MaxMotorTorque);
            b3Joint_WakeBodies(Joint);
        }
        if (Wheel->SteeringAngle != Body.Wheel->SteeringAngle)
        {
            b3WheelJoint_SetTargetSteeringAngle(Joint, Steering);
            b3Joint_WakeBodies(Joint);
        }
        Body.Wheel = *Wheel;
        return;
    }
    DestroyWheel(Body);
    if (!bWanted)
    {
        return;
    }

    // The joint's frame on the parent springs along x, the parent's up axis, and turns about z, its right axis; the wheel's frame lines up with it where the wheel is now
    const b3Matrix3 Axes{.cx = {0.0f, 0.0f, 1.0f}, .cy = {1.0f, 0.0f, 0.0f}, .cz = {0.0f, 1.0f, 0.0f}};
    const b3Quat FrameOnParent = b3MakeQuatFromMatrix(&Axes);
    const FTransform& ParentPlaced = Parent->Transform;
    const FTransform& WheelPlaced = Body.Transform;
    b3WheelJointDef Definition = b3DefaultWheelJointDef();
    Definition.base.userData = FBox3D::ToUserData(Body.Entity.GetNumber());
    Definition.base.bodyIdA = b3LoadBodyId(Parent->BodyId);
    Definition.base.bodyIdB = b3LoadBodyId(Body.BodyId);
    Definition.base.localFrameA.p = FBox3D::ToMeters(ParentPlaced.Rotation.Inverse().RotateVector(WheelPlaced.Location - ParentPlaced.Location));
    Definition.base.localFrameA.q = FrameOnParent;
    Definition.base.localFrameB.p = {0.0f, 0.0f, 0.0f};
    Definition.base.localFrameB.q = b3InvMulQuat(FBox3D::ToQuat(WheelPlaced.Rotation), b3MulQuat(FBox3D::ToQuat(ParentPlaced.Rotation), FrameOnParent));
    Definition.enableSuspensionSpring = Wheel->SuspensionFrequency > 0.0f;
    Definition.suspensionHertz = Wheel->SuspensionFrequency;
    Definition.suspensionDampingRatio = Wheel->SuspensionDamping;
    Definition.enableSuspensionLimit = true;
    Definition.lowerSuspensionLimit = -Travel;
    Definition.upperSuspensionLimit = Travel;
    Definition.enableSpinMotor = Wheel->MaxMotorTorque > 0.0f;
    Definition.maxSpinTorque = Wheel->MaxMotorTorque;
    Definition.spinSpeed = FMath::DegreesToRadians(Wheel->MotorSpeed);
    Definition.enableSteering = Wheel->bSteering;
    Definition.steeringHertz = Wheel->SteeringFrequency;
    Definition.maxSteeringTorque = Wheel->MaxSteeringTorque;
    Definition.targetSteeringAngle = Steering;
    Definition.enableSteeringLimit = true;
    Definition.lowerSteeringLimit = -MaxSteering;
    Definition.upperSteeringLimit = MaxSteering;
    Body.WheelJointId = b3StoreJointId(b3CreateWheelJoint(b3LoadWorldId(WorldId), &Definition));
    Body.WheelParentId = Parent->BodyId;
    Body.Wheel = *Wheel;
}

void MPhysics3D::TakeJoint(FBody& Body)
{
    // The body the joint holds on to: the one Other names, else the parent's, else an anchor in the world (0)
    const FJoint3DComponent* const Joint = Body.Entity.Find<FJoint3DComponent>();
    bool bWanted = Joint != nullptr;
    uint64 OtherId = 0;
    if (bWanted && Joint->Other.IsSet())
    {
        // Without its other body, the joint waits for a body to be made, said once
        const FBody* const Other = FindBody(Joint->Other.Resolve(*Body.Entity.GetWorld()));
        bWanted = Other != nullptr && Other != &Body;
        OtherId = bWanted ? Other->BodyId : 0;
        if (Other == nullptr && !WaitingJoints.Contains(Body.Entity))
        {
            WaitingJoints.Add(Body.Entity);
        }
        if (!bWanted && !Body.bJointWarned)
        {
            Body.bJointWarned = true;
            FLog::Warning(LogPhysics3D, "The Joint 3D of '{}' holds on to itself, or to an entity without a body. Name another entity with a Body 3D or a Collider 3D.", Body.Entity.GetName());
        }
    }
    else if (const FBody* const Parent = bWanted ? FindBody(Body.Entity.GetParent()) : nullptr)
    {
        OtherId = Parent->BodyId;
    }
    const b3JointId Id = b3LoadJointId(Body.JointId);
    const bool bAlive = Body.JointId != 0 && b3Joint_IsValid(Id);
    if (bAlive && bWanted && OtherId == Body.JointOtherId && HasSameJoint(*Body.Joint, *Joint))
    {
        // Only what gameplay drives a hinge with changed
        if (Joint->MotorSpeed != Body.Joint->MotorSpeed)
        {
            b3RevoluteJoint_SetMotorSpeed(Id, FMath::DegreesToRadians(Joint->MotorSpeed));
            b3Joint_WakeBodies(Id);
        }
        if (Joint->MaxMotorTorque != Body.Joint->MaxMotorTorque)
        {
            b3RevoluteJoint_EnableMotor(Id, Joint->MaxMotorTorque > 0.0f);
            b3RevoluteJoint_SetMaxMotorTorque(Id, Joint->MaxMotorTorque);
            b3Joint_WakeBodies(Id);
        }
        Body.Joint = *Joint;
        return;
    }
    DestroyJoint(Body);
    if (!bWanted)
    {
        return;
    }

    // The joint is where the entity is, its z axis along the hinge's axis; on the other body, the same frame where it is now
    const b3BodyId Own = b3LoadBodyId(Body.BodyId);
    const b3WorldTransform Placed = b3Body_GetTransform(Own);
    const b3Quat Frame = FBox3D::GetFrameAlong(Joint->Type == EJoint3DType::Hinge ? Joint->Axis : FVector::Up());
    b3BodyId Other = b3LoadBodyId(OtherId);
    if (OtherId == 0)
    {
        b3BodyDef Anchor = b3DefaultBodyDef();
        Anchor.type = b3_staticBody;
        Anchor.position = Placed.p;
        Anchor.rotation = Placed.q;
        Other = b3CreateBody(b3LoadWorldId(WorldId), &Anchor);
        Body.AnchorId = b3StoreBodyId(Other);
    }
    const b3WorldTransform OtherPlaced = b3Body_GetTransform(Other);
    const auto Join = [&](b3JointDef& Base)
    {
        Base.userData = FBox3D::ToUserData(Body.Entity.GetNumber());
        Base.bodyIdA = Other;
        Base.bodyIdB = Own;
        Base.localFrameA.p = b3InvRotateVector(OtherPlaced.q, b3SubPos(Placed.p, OtherPlaced.p));
        Base.localFrameA.q = b3InvMulQuat(OtherPlaced.q, b3MulQuat(Placed.q, Frame));
        Base.localFrameB.p = {0.0f, 0.0f, 0.0f};
        Base.localFrameB.q = Frame;
        Base.collideConnected = Joint->bCollideConnected;
    };
    if (Joint->Type == EJoint3DType::Fixed)
    {
        b3WeldJointDef Definition = b3DefaultWeldJointDef();
        Join(Definition.base);
        Body.JointId = b3StoreJointId(b3CreateWeldJoint(b3LoadWorldId(WorldId), &Definition));
    }
    else
    {
        b3RevoluteJointDef Definition = b3DefaultRevoluteJointDef();
        Join(Definition.base);
        Definition.enableLimit = Joint->bLimited;
        Definition.lowerAngle = FMath::DegreesToRadians(FMath::Min(Joint->LowerAngle, 0.0f));
        Definition.upperAngle = FMath::DegreesToRadians(FMath::Max(Joint->UpperAngle, 0.0f));
        Definition.enableMotor = Joint->MaxMotorTorque > 0.0f;
        Definition.maxMotorTorque = Joint->MaxMotorTorque;
        Definition.motorSpeed = FMath::DegreesToRadians(Joint->MotorSpeed);
        Body.JointId = b3StoreJointId(b3CreateRevoluteJoint(b3LoadWorldId(WorldId), &Definition));
    }
    Body.JointOtherId = OtherId;
    Body.Joint = *Joint;
}

void MPhysics3D::WriteToEntities()
{
    ENGINE_TRACE_SCOPE("Physics3D.Write");

    // The bodies that the step moved, marked first, so a child's place is made relative to where
    // its parent is now in any order; a kinematic body moves only by its own velocities, and one
    // sent to a place is already there
    const b3BodyEvents Moves = b3World_GetBodyEvents(b3LoadWorldId(WorldId));
    TArray<int32> Moved;
    for (int32 Event = 0; Event < Moves.moveCount; ++Event)
    {
        const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(Moves.moveEvents[Event].userData));
        if (Index == nullptr || !Bodies[*Index].Settings.IsSet())
        {
            continue;
        }
        const FBody& Body = Bodies[*Index];
        const bool bDriven = Body.Settings->Type == EBody3DType::Kinematic && !Body.bTargeted && (Body.Settings->Velocity != FVector{} || Body.Settings->AngularVelocity != FVector{});
        if (Body.Settings->Type == EBody3DType::Dynamic || bDriven)
        {
            Moved.Add(*Index);
            Bodies[*Index].bMoved = true;
        }
    }
    for (const int32 Index : Moved)
    {
        FBody& Body = Bodies[Index];
        const b3BodyId Id = b3LoadBodyId(Body.BodyId);

        // A body at rest changes nothing, so the change lists hear only of the bodies that moved
        FTransform Local;
        const FTransform Placed = ComputeNewWorld(Body.Entity, &Local);
        if (!(Body.Entity.Get<FTransformComponent>().Local == Local))
        {
            Body.Entity.Edit<FTransformComponent>().Local = Local;
        }
        const FVector Velocity = FBox3D::FromMeters(b3Body_GetLinearVelocity(Id));
        const FVector AngularVelocity = FBox3D::FromRadians(b3Body_GetAngularVelocity(Id));
        if (const FBody3DComponent& Settings = Body.Entity.Get<FBody3DComponent>(); Settings.Velocity != Velocity || Settings.AngularVelocity != AngularVelocity)
        {
            FBody3DComponent& Changed = Body.Entity.Edit<FBody3DComponent>();
            Changed.Velocity = Velocity;
            Changed.AngularVelocity = AngularVelocity;
        }
        Body.Transform = Placed;
        Body.Settings->Velocity = Velocity;
        Body.Settings->AngularVelocity = AngularVelocity;
    }
    for (const int32 Index : Moved)
    {
        Bodies[Index].bMoved = false;
    }

    // A kinematic body sent to a place goes on at the velocities gameplay gave it
    for (const MEntity Entity : Targeted)
    {
        if (FBody* const Body = FindBody(Entity))
        {
            b3Body_SetLinearVelocity(b3LoadBodyId(Body->BodyId), FBox3D::ToMeters(Body->Settings->Velocity));
            b3Body_SetAngularVelocity(b3LoadBodyId(Body->BodyId), FBox3D::ToRadians(Body->Settings->AngularVelocity));
            Body->bTargeted = false;
        }
    }
    Targeted.SetNum(0);
}

FTransform MPhysics3D::ComputeNewWorld(MEntity Entity, FTransform* OutLocal) const
{
    // A body that the step moved is where the step left it; anything else keeps its place on its parent
    const MEntity Parent = Entity.GetParent();
    const bool bParent = Parent.IsValid() && Parent.Has<FTransformComponent>();
    const FTransformComponent& Transform = Entity.Get<FTransformComponent>();
    const FTransform ParentWorld = bParent ? ComputeNewWorld(Parent, nullptr) : FTransform();
    const FBody* const Body = FindBody(Entity);
    if (Body == nullptr || !Body->bMoved)
    {
        if (OutLocal != nullptr)
        {
            *OutLocal = Transform.Local;
        }
        return bParent ? Transform.Local * ParentWorld : Transform.World;
    }

    // Made local to the parent, then back, as the world computes it, so the next take finds it unchanged
    const b3WorldTransform Where = b3Body_GetTransform(b3LoadBodyId(Body->BodyId));
    FTransform Placed = Transform.World;
    Placed.Location = FBox3D::FromPosition(Origin, Where.p);
    Placed.Rotation = FBox3D::FromQuat(Where.q);
    const FTransform Local = bParent ? Placed.GetRelativeTo(ParentWorld) : Placed;
    if (OutLocal != nullptr)
    {
        *OutLocal = Local;
    }
    return bParent ? Local * ParentWorld : Placed;
}

const MPhysics3D::FBody* MPhysics3D::FindBody(MEntity Entity) const
{
    if (!Entity.IsValid())
    {
        return nullptr;
    }
    const int32* const Index = BodyIndices.Find(Entity.GetNumber());
    return Index != nullptr && Bodies[*Index].Entity == Entity ? &Bodies[*Index] : nullptr;
}

MPhysics3D::FBody* MPhysics3D::FindBody(MEntity Entity)
{
    return const_cast<FBody*>(static_cast<const MPhysics3D*>(this)->FindBody(Entity));
}

MEntity MPhysics3D::FindBodyEntity(uint64 BodyId) const
{
    const b3BodyId Id = b3LoadBodyId(BodyId);
    if (!b3Body_IsValid(Id))
    {
        return MEntity();
    }
    const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(b3Body_GetUserData(Id)));
    return Index != nullptr && Bodies[*Index].BodyId == BodyId ? Bodies[*Index].Entity : MEntity();
}

MEntity MPhysics3D::FindShapeEntity(uint64 ShapeId) const
{
    const b3ShapeId Shape = b3LoadShapeId(ShapeId);
    if (!b3Shape_IsValid(Shape))
    {
        return MEntity();
    }
    return FindBodyEntity(b3StoreBodyId(b3Shape_GetBody(Shape)));
}

bool MPhysics3D::SetTouching(MEntity A, MEntity B, bool bTouching)
{
    if (!A.IsValid() || !B.IsValid())
    {
        return false;
    }
    for (int32 Index = 0; Index < Touching.Num(); ++Index)
    {
        FTouch& Touch = Touching[Index];
        if (Touch.IsPair(A, B))
        {
            Touch.ShapePairs += bTouching ? 1 : -1;
            if (Touch.ShapePairs > 0)
            {
                return false;
            }
            Ended.Add({.A = Touch.A, .B = Touch.B, .Point = FVector{}, .Normal = FVector{}});
            Touching.RemoveAt(Index);
            return true;
        }
    }
    if (!bTouching)
    {
        return false;
    }
    Touching.Add({.A = A, .B = B, .ShapePairs = 1});
    return true;
}

void MPhysics3D::ReadEvents()
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Ended.SetNum(0);
    const b3WorldId Id = b3LoadWorldId(WorldId);
    const b3ContactEvents Touches = b3World_GetContactEvents(Id);
    for (int32 Index = 0; Index < Touches.beginCount; ++Index)
    {
        const b3ContactBeginTouchEvent& Event = Touches.beginEvents[Index];
        // A body of several shapes begins touching once, with its first pair of shapes
        const MEntity A = FindShapeEntity(b3StoreShapeId(Event.shapeIdA));
        const MEntity B = FindShapeEntity(b3StoreShapeId(Event.shapeIdB));
        if (!SetTouching(A, B, true))
        {
            continue;
        }

        // Where they touch: the middle of the points of the deepest manifold, so a box flat on the ground touches at its
        // center, not at a corner; between the two bodies when the contact has no points
        const b3Pos CenterA = b3Body_GetPosition(b3Shape_GetBody(Event.shapeIdA));
        const b3Pos CenterB = b3Body_GetPosition(b3Shape_GetBody(Event.shapeIdB));
        b3Pos Point = b3OffsetPos(CenterA, b3MulSV(0.5f, b3SubPos(CenterB, CenterA)));
        b3Vec3 Normal = b3Normalize(b3SubPos(CenterB, CenterA));
        if (b3Contact_IsValid(Event.contactId))
        {
            const b3ContactData Data = b3Contact_GetData(Event.contactId);
            int32 Deepest = IndexNone;
            float Least = FLT_MAX;
            for (int32 Manifold = 0; Manifold < Data.manifoldCount; ++Manifold)
            {
                for (int32 Corner = 0; Corner < Data.manifolds[Manifold].pointCount; ++Corner)
                {
                    if (Data.manifolds[Manifold].points[Corner].separation < Least)
                    {
                        Least = Data.manifolds[Manifold].points[Corner].separation;
                        Deepest = Manifold;
                    }
                }
            }
            if (Deepest != IndexNone)
            {
                const b3Manifold& Manifold = Data.manifolds[Deepest];
                b3Vec3 Sum{0.0f, 0.0f, 0.0f};
                for (int32 Corner = 0; Corner < Manifold.pointCount; ++Corner)
                {
                    Sum = b3Add(Sum, Manifold.points[Corner].anchorA);
                }
                const b3Pos Center = b3Body_GetWorldCenterOfMass(b3Shape_GetBody(Data.shapeIdA));
                Point = b3OffsetPos(Center, b3MulSV(1.0f / static_cast<float>(Manifold.pointCount), Sum));
                Normal = B3_ID_EQUALS(Data.shapeIdA, Event.shapeIdA) ? Manifold.normal : b3Neg(Manifold.normal);
            }
        }
        Contacts.Add({.A = A, .B = B, .Point = FBox3D::FromPosition(Origin, Point), .Normal = FBox3D::FromDirection(Normal)});
    }
    for (int32 Index = 0; Index < Touches.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Touches.endEvents[Index].shapeIdA)), FindShapeEntity(b3StoreShapeId(Touches.endEvents[Index].shapeIdB)), false);
    }
    const b3SensorEvents Sensors = b3World_GetSensorEvents(Id);
    for (int32 Index = 0; Index < Sensors.beginCount; ++Index)
    {
        const b3SensorBeginTouchEvent& Event = Sensors.beginEvents[Index];
        const MEntity Sensor = FindShapeEntity(b3StoreShapeId(Event.sensorShapeId));
        const MEntity Visitor = FindShapeEntity(b3StoreShapeId(Event.visitorShapeId));
        if (SetTouching(Sensor, Visitor, true))
        {
            const b3Pos SensorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.sensorShapeId));
            const b3Pos VisitorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.visitorShapeId));
            Contacts.Add({.A = Sensor, .B = Visitor, .Point = FBox3D::FromPosition(Origin, VisitorCenter), .Normal = FBox3D::FromDirection(b3Normalize(b3SubPos(VisitorCenter, SensorCenter)))});
        }
    }
    for (int32 Index = 0; Index < Sensors.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].sensorShapeId)), FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].visitorShapeId)), false);
    }

    // A forgotten pair whose shapes did not begin touching again has ended: its entity was switched off, or its shapes were made again apart
    int32 Index = 0;
    while (Index < Touching.Num())
    {
        if (Touching[Index].ShapePairs > 0)
        {
            ++Index;
            continue;
        }
        Ended.Add({.A = Touching[Index].A, .B = Touching[Index].B, .Point = FVector{}, .Normal = FVector{}});
        Touching.RemoveAt(Index);
    }
}

void MPhysics3D::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them; an entity a call destroyed hears nothing more
    const TArray<FContact3D> Began(Contacts);
    for (const FContact3D& Contact : Began)
    {
        if (const FBody3DEvents* const Events = Contact.A.Find<FBody3DEvents>(); Events != nullptr && Contact.B.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch3D{.Other = Contact.B, .Point = Contact.Point, .Normal = Contact.Normal});
        }
        if (const FBody3DEvents* const Events = Contact.B.Find<FBody3DEvents>(); Events != nullptr && Contact.A.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch3D{.Other = Contact.A, .Point = Contact.Point, .Normal = -Contact.Normal});
        }
    }
    const TArray<FContact3D> Stopped(Ended);
    for (const FContact3D& Pair : Stopped)
    {
        if (const FBody3DEvents* const Events = Pair.A.Find<FBody3DEvents>(); Events != nullptr && Pair.B.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.B);
        }
        if (const FBody3DEvents* const Events = Pair.B.Find<FBody3DEvents>(); Events != nullptr && Pair.A.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.A);
        }
    }
}

bool MPhysics3D::IsTouching(MEntity A, MEntity B) const
{
    return Touching.ContainsByPredicate([A, B](const FTouch& Touch)
    {
        return Touch.IsPair(A, B);
    });
}

TArray<MEntity> MPhysics3D::GetTouching(MEntity Entity) const
{
    TArray<MEntity> Found;
    for (const FTouch& Touch : Touching)
    {
        if (Touch.A == Entity)
        {
            Found.Add(Touch.B);
        }
        else if (Touch.B == Entity)
        {
            Found.Add(Touch.A);
        }
    }
    return Found;
}

TOptional<FHit3D> MPhysics3D::CastRay(const FVector& From, const FVector& To, MEntity Ignored, uint64 Layers) const
{
    return CastProxy(From, To, nullptr, Ignored, Layers);
}

TOptional<FHit3D> MPhysics3D::CastSphere(const FVector& From, const FVector& To, float Radius, MEntity Ignored, uint64 Layers) const
{
    const b3Vec3 Center{0.0f, 0.0f, 0.0f};
    const b3ShapeProxy Ball{.points = &Center, .count = 1, .radius = Radius / CentimetersPerMeter};
    return CastProxy(From, To, &Ball, Ignored, Layers);
}

TArray<MEntity> MPhysics3D::OverlapSphere(const FVector& Center, float Radius, uint64 Layers) const
{
    const b3Vec3 Middle{0.0f, 0.0f, 0.0f};
    return OverlapProxy(Center, b3ShapeProxy{.points = &Middle, .count = 1, .radius = Radius / CentimetersPerMeter}, Layers);
}

TArray<MEntity> MPhysics3D::OverlapBox(const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers) const
{
    // The box's eight corners, around its center
    b3Vec3 Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector Half{(Corner & 1) != 0 ? Size.X * 0.5f : -Size.X * 0.5f, (Corner & 2) != 0 ? Size.Y * 0.5f : -Size.Y * 0.5f, (Corner & 4) != 0 ? Size.Z * 0.5f : -Size.Z * 0.5f};
        Corners[Corner] = FBox3D::ToMeters(Rotation.RotateVector(Half));
    }
    return OverlapProxy(Center, b3ShapeProxy{.points = Corners, .count = 8, .radius = 0.0f}, Layers);
}

TOptional<FHit3D> MPhysics3D::CastProxy(const FVector& From, const FVector& To, const b3ShapeProxy* Proxy, MEntity Ignored, uint64 Layers) const
{
    FBox3D::FCast Cast;
    const FBody* const Skipped = FindBody(Ignored);
    Cast.IgnoredBody = Skipped != nullptr ? Skipped->BodyId : 0;
    const FVector Path = To - From;
    const b3WorldId World = b3LoadWorldId(WorldId);
    if (Proxy == nullptr)
    {
        b3World_CastRay(World, FBox3D::ToPosition(Origin, From), FBox3D::ToMeters(Path), FBox3D::GetQueryFilter(Layers), &FBox3D::OnCastHit, &Cast);
    }
    else
    {
        b3World_CastShape(World, FBox3D::ToPosition(Origin, From), Proxy, FBox3D::ToMeters(Path), FBox3D::GetQueryFilter(Layers), &FBox3D::OnCastHit, &Cast);
    }
    const MEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : MEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    return FHit3D{.Entity = Entity, .Point = FBox3D::FromPosition(Origin, Cast.Point), .Normal = FBox3D::FromDirection(Cast.Normal), .Distance = Path.Length() * Cast.Fraction};
}

TArray<MEntity> MPhysics3D::OverlapProxy(const FVector& Center, const b3ShapeProxy& Proxy, uint64 Layers) const
{
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, Center), &Proxy, FBox3D::GetQueryFilter(Layers), &FBox3D::OnOverlap, &Shapes);
    TArray<MEntity> Found;
    for (const uint64 Shape : Shapes)
    {
        if (const MEntity Entity = FindShapeEntity(Shape); Entity.IsValid())
        {
            Found.AddUnique(Entity);
        }
    }
    return Found;
}

uint64 MPhysics3D::GetLayerMask(FStringView Layer) const
{
    const int32 Index = LayerNames.IndexOfByPredicate([Layer](const FString& Name)
        { return Name == Layer; });
    if (Index == IndexNone)
    {
        return 0;
    }
    return Index < MaxLayers ? uint64{1} << Index : uint64{1};
}

uint64 MPhysics3D::AddLayer(FStringView Layer)
{
    // Past the last bit, a new name shares Default's, said once for each name
    if (!LayerNames.ContainsByPredicate([Layer](const FString& Name)
            { return Name == Layer; }))
    {
        if (LayerNames.Num() >= MaxLayers)
        {
            FLog::Error(LogPhysics3D, "The collider layer '{}' is one too many: there can be {} layers. It shares the layer Default.", Layer, MaxLayers);
        }
        LayerNames.Add(FString(Layer));
    }
    return GetLayerMask(Layer);
}

float MPhysics3D::GetWheelSpinSpeed(MEntity Wheel) const
{
    const FBody* const Body = FindBody(Wheel);
    if (Body == nullptr || Body->WheelJointId == 0 || !b3Joint_IsValid(b3LoadJointId(Body->WheelJointId)))
    {
        return 0.0f;
    }
    return FMath::RadiansToDegrees(b3WheelJoint_GetSpinSpeed(b3LoadJointId(Body->WheelJointId)));
}

int32 MPhysics3D::GetShapeCount(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetShapeCount(b3LoadBodyId(Body->BodyId)) : 0;
}

float MPhysics3D::GetMass(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetMass(b3LoadBodyId(Body->BodyId)) : 0.0f;
}

void MPhysics3D::ShiftOrigin(const FVector& Offset)
{
    // The bodies stay where they are; only the measures from the engine's origin change
    Origin[0] += static_cast<double>(Offset.X) / static_cast<double>(CentimetersPerMeter);
    Origin[1] += static_cast<double>(Offset.Y) / static_cast<double>(CentimetersPerMeter);
    Origin[2] += static_cast<double>(Offset.Z) / static_cast<double>(CentimetersPerMeter);
    for (FBody& Body : Bodies)
    {
        Body.Transform.Location -= Offset;
    }
    for (FContact3D& Contact : Contacts)
    {
        Contact.Point -= Offset;
    }
    for (FRecentContact& Recent : RecentContacts)
    {
        Recent.Contact.Point -= Offset;
    }
}

const FGrayImage* MPhysics3D::FindHeightMap(FAssetId Id, MEntity Entity)
{
    if (Loader == nullptr)
    {
        ReportAsset({.Id = Id}, Entity, "The physics has no asset loader.");
        return nullptr;
    }
    const TResult<TSharedPtr<const FGrayImage>> Loaded = Loader->LoadHeightMap(Id);
    if (Loaded.IsError())
    {
        ReportAsset({.Id = Id}, Entity, Loaded.GetError().Message);
        return nullptr;
    }

    // Holding the heights keeps them loaded; a reloaded image is a new copy, whose problems are reported anew
    TSharedPtr<const FGrayImage>& Held = HeightMaps.FindOrAdd(Id);
    if (Held != Loaded.GetValue())
    {
        Held = Loaded.GetValue();
        FailedAssets.Remove({.Id = Id});
    }
    return Held.Get();
}

void MPhysics3D::ReleaseHeightMaps()
{
    if (!bHeightFieldsDestroyed)
    {
        return;
    }
    bHeightFieldsDestroyed = false;
    TSet<FAssetId> Used;
    for (const FBody& Body : Bodies)
    {
        if (Body.HeightField != nullptr && Body.Collider.IsSet())
        {
            Used.Add(Body.Collider->HeightMap);
        }
    }
    TArray<FAssetId> Unused;
    for (const auto& [Id, Map] : HeightMaps)
    {
        if (!Used.Contains(Id))
        {
            Unused.Add(Id);
        }
    }
    for (const FAssetId Id : Unused)
    {
        HeightMaps.Remove(Id);
    }
}

void MPhysics3D::PrepareCollisions(TArrayView<const MEntity> Entities)
{
    // What each mesh is asked for, when its art gives no pieces: the triangles or one hull; a mesh made already,
    // with what is asked for, is left out, so a moving body costs nothing here. Each is kept with an entity to name in a report
    struct FWanted
    {
        /** The mesh's collision */
        FAssetCollision* Collision = nullptr;

        /** The first entity that asked for it */
        MEntity Entity;
    };
    TArray<FWanted> Wanted;
    for (const MEntity Entity : Entities)
    {
        const FCollider3DComponent* const Collider = WantsBody(Entity) ? Entity.Find<FCollider3DComponent>() : nullptr;
        if (Collider == nullptr || Collider->Shape != ECollider3DShape::Mesh)
        {
            continue;
        }
        const FMeshKey Key = GetMeshKey(Entity, *Collider);
        if (!Key.Id.IsValid())
        {
            continue;
        }
        const FBody3DComponent* const Settings = Entity.Find<FBody3DComponent>();
        const TOptional<FBody3DComponent> Body = Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
        FAssetCollision& Collision = Collisions.FindOrAdd(Key);
        Collision.Key = Key;
        Collision.Wanted |= FBox3D::UsesTriangles(FBox3D::GetType(Body, *Collider), Collider->bSensor) ? FAssetCollision::TrianglesPart : FAssetCollision::HullPart;
        const bool bListed = Wanted.ContainsByPredicate([&Collision](const FWanted& Each)
        {
            return Each.Collision == &Collision;
        });
        if ((Collision.Mesh.IsValid() && !NeedsBuild(Collision)) || bListed)
        {
            continue;
        }
        Wanted.Add({&Collision, Entity});
    }
    if (Wanted.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Physics3D.Cook");
    if (Loader == nullptr)
    {
        for (const FWanted& Each : Wanted)
        {
            const FMeshKey Key = Each.Collision->Key;
            ReportAsset(Key, Each.Entity, "The physics has no asset loader.");
            Collisions.Remove(Key);
        }
        return;
    }

    // The meshes not read yet are read side by side on the loader's workers, then waited for one by one; while a reload runs, a mesh is the copy read before
    for (const FWanted& Each : Wanted)
    {
        if (!Each.Collision->Mesh.IsValid())
        {
            Loader->RequestMeshData(Each.Collision->Key.Id);
        }
    }
    TArray<FAssetCollision*> ToBuild;
    for (const FWanted& Each : Wanted)
    {
        FAssetCollision& Collision = *Each.Collision;
        if (!Collision.Mesh.IsValid())
        {
            Collision.Mesh = Loader->FindMeshData(Collision.Key.Id);
        }
        if (!Collision.Mesh.IsValid())
        {
            const TResult<TSharedPtr<const FMeshData>> Loaded = Loader->LoadMeshData(Collision.Key.Id);
            if (Loaded.IsError())
            {
                const FMeshKey Key = Collision.Key;
                ReportAsset(Key, Each.Entity, Loaded.GetError().Message);
                Collisions.Remove(Key);
                continue;
            }
            Collision.Mesh = Loaded.GetValue();
        }
        ToBuild.Add(&Collision);
    }
    BuildCollisions(ToBuild);
}

void MPhysics3D::BuildCollisions(TArrayView<FAssetCollision* const> Built)
{
    // Each collision on its own worker: a big mesh's hull or triangles take the longest, and the others go on beside it
    const auto Build = [Built](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            BuildCollision(*Built[Index]);
        }
    };
    if (Jobs != nullptr)
    {
        Jobs->ParallelFor(Built.Num(), 1, Build);
    }
    else
    {
        Build(0, Built.Num(), 0);
    }
}

void MPhysics3D::BuildCollision(FAssetCollision& Collision)
{
    const uint8 Lacking = Collision.Wanted & ~Collision.Built;
    Collision.Built |= Collision.Wanted;
    const FMeshData& Mesh = *Collision.Mesh;

    // A part the mesh does not have has no sections and no pieces, so it gives nothing
    if (Collision.Key.Part != 0)
    {
        const int32 Part = Mesh.Parts.IndexOfByPredicate([&Mesh, &Collision](const FMeshPart& Each)
        {
            return Mesh.Nodes.IsValidIndex(Each.Node) && FMeshes::GetPartKey(Mesh.Nodes[Each.Node].Name) == Collision.Key.Part;
        });
        Collision.Part = Part != IndexNone ? Part : FAssetCollision::MissingPart;
    }
    if ((Lacking & FAssetCollision::PiecesPart) != 0)
    {
        MakePieces(Collision);
    }

    // With the art's pieces, the hull and the triangles are never needed
    if (!Collision.Pieces.IsEmpty())
    {
        Collision.Built = FAssetCollision::PiecesPart | FAssetCollision::HullPart | FAssetCollision::TrianglesPart;
        return;
    }
    if ((Lacking & FAssetCollision::HullPart) != 0)
    {
        const TArray<FVector> Points = FMeshes::GetFullMeshPoints(Mesh, Collision.Part);
        Collision.Hull = MakeHull(Points);
    }
    if ((Lacking & FAssetCollision::TrianglesPart) != 0)
    {
        Collision.Triangles = MakeTriangles(Mesh, Collision.Part);
    }
}

void MPhysics3D::ReloadCollisions()
{
    if (Loader == nullptr || Loader->GetMeshReadCount() == SeenMeshReads)
    {
        return;
    }
    SeenMeshReads = Loader->GetMeshReadCount();

    // A mesh the loader has a new copy of is made again, asked for what the old one was
    TArray<FAssetCollision> Old;
    TArray<FAssetCollision*> Reloaded;
    for (auto& [Key, Collision] : Collisions)
    {
        const TSharedPtr<const FMeshData> Mesh = Loader->FindMeshData(Key.Id);
        if (!Mesh.IsValid() || Mesh == Collision.Mesh)
        {
            continue;
        }
        FAssetCollision Fresh;
        Fresh.Key = Key;
        Fresh.Mesh = Mesh;
        Fresh.Wanted = Collision.Wanted;
        Old.Add(MoveTemp(Collision));
        Collision = MoveTemp(Fresh);
        FailedAssets.Remove(Key);
        Reloaded.Add(&Collision);
    }
    if (Reloaded.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Physics3D.Cook");
    BuildCollisions(Reloaded);

    // The old collision lives until the bodies that use it have new shapes: triangle shapes point into it
    for (FBody& Body : Bodies)
    {
        const bool bReloaded = Old.ContainsByPredicate([&Body](const FAssetCollision& Each)
        {
            return Each.Key == Body.MeshKey;
        });
        if (bReloaded && Body.Collider.IsSet() && Body.Collider->Shape == ECollider3DShape::Mesh)
        {
            RemakeShapes(Body);
        }
    }
}

void MPhysics3D::MakeMeshShapes(FBody& Body, FAssetCollision& Collision, const b3ShapeDef& Shape)
{
    // Every shape follows the entity's scale: a hull exactly, at any scale, even a mirrored one
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const FVector Scale = Body.Transform.Scale;
    const b3Vec3 ShapeScale{Scale.X, Scale.Y, Scale.Z};
    const auto AddHull = [this, &Body, Id, &Shape, ShapeScale](const b3HullData* Hull)
    {
        const b3ShapeId Made = b3CreateTransformedHullShape(Id, &Shape, Hull, {.p = b3Vec3_zero, .q = b3Quat_identity}, ShapeScale);
        if (B3_IS_NULL(Made))
        {
            // Only this entity's scale is wrong; other entities may use the mesh
            FLog::Error(LogPhysics3D, "The collision of '{}' is flat at the entity's scale. Give the entity a scale above zero on every axis.", Body.Entity.GetName());
        }
    };

    // The take readied what the body needs; a need it did not foresee is made here, on this thread
    const bool bTriangles = FBox3D::UsesTriangles(b3Body_GetType(Id), Shape.isSensor);
    Collision.Wanted |= bTriangles ? FAssetCollision::TrianglesPart : FAssetCollision::HullPart;
    if (NeedsBuild(Collision))
    {
        BuildCollision(Collision);
    }
    if (Collision.Part == FAssetCollision::MissingPart)
    {
        const FStaticMeshComponent* const Drawn = Body.Entity.Find<FStaticMeshComponent>();
        const FString Part = Drawn != nullptr ? Drawn->Part : FString();
        ReportAsset(Body.MeshKey, Body.Entity, FString::Format("It has no part '{}', the part its Static Mesh draws.", Part));
        return;
    }

    // The art's pieces: a ball or a capsule keeps its roundness, so it takes the smallest of the scale's axes
    if (!Collision.Pieces.IsEmpty())
    {
        const float Smallest = FMath::Min(FMath::Min(FMath::Abs(Scale.X), FMath::Abs(Scale.Y)), FMath::Abs(Scale.Z));
        for (const FCollisionPiece& Piece : Collision.Pieces)
        {
            if (Piece.Hull != nullptr)
            {
                AddHull(Piece.Hull);
                continue;
            }
            const b3Vec3 Start = FBox3D::ToMeters({Piece.Start.X * Scale.X, Piece.Start.Y * Scale.Y, Piece.Start.Z * Scale.Z});
            const b3Vec3 End = FBox3D::ToMeters({Piece.End.X * Scale.X, Piece.End.Y * Scale.Y, Piece.End.Z * Scale.Z});
            const float Radius = Piece.Radius * Smallest / CentimetersPerMeter;
            if (Piece.Start == Piece.End)
            {
                const b3Sphere Sphere{.center = Start, .radius = Radius};
                b3CreateSphereShape(Id, &Shape, &Sphere);
            }
            else
            {
                const b3Capsule Capsule{.center1 = Start, .center2 = End, .radius = Radius};
                b3CreateCapsuleShape(Id, &Shape, &Capsule);
            }
        }
        return;
    }

    // Without pieces, a static body collides on the mesh's own triangles; any other body, and a sensor, on one hull around them
    if (bTriangles)
    {
        if (Collision.Triangles == nullptr)
        {
            ReportAsset(Body.MeshKey, Body.Entity, "It has no triangles that are not flat.");
            return;
        }
        b3ShapeDef Triangles = Shape;
        Triangles.enableSensorEvents = false;
        b3CreateMeshShape(Id, &Triangles, Collision.Triangles, ShapeScale);
        return;
    }
    if (Collision.Hull == nullptr)
    {
        ReportAsset(Body.MeshKey, Body.Entity, "Its points lie on a plane or a line, or there are fewer than four.");
        return;
    }
    AddHull(Collision.Hull);
}

void MPhysics3D::MakePieces(FAssetCollision& Collision)
{
    // A part's pieces lie in the part's own space, as its triangles do
    const FMeshData& Mesh = *Collision.Mesh;
    const bool bPart = Mesh.Parts.IsValidIndex(Collision.Part);
    const FTransform Space = bPart ? FMeshes::GetNodeTransform(Mesh, Mesh.Parts[Collision.Part].Node) : FTransform();
    for (const FMeshCollision& Source : Mesh.Collision)
    {
        if (Source.Points.IsEmpty() || Source.Part != Collision.Part)
        {
            continue;
        }
        const FTransform Node = FMeshes::GetNodeTransform(Mesh, Source.Node).GetRelativeTo(Space);
        const FString Name = Source.Node >= 0 && Source.Node < Mesh.Nodes.Num() ? Mesh.Nodes[Source.Node].Name : FString("its own");
        FCollisionPiece Piece;

        // A ball or a capsule is fitted in its node's space, along the longest side of the box around its points; a capsule
        // whose points stray from the fitted one, such as a box named a capsule, is its hull instead
        bool bRound = false;
        if (Source.Shape == EMeshCollisionShape::Sphere || Source.Shape == EMeshCollisionShape::Capsule)
        {
            FVector Min = Source.Points[0];
            FVector Max = Source.Points[0];
            for (const FVector& Point : Source.Points)
            {
                Min = FVector::Min(Min, Point);
                Max = FVector::Max(Max, Point);
            }
            const FVector Center = (Min + Max) * 0.5f;
            const FVector Half = (Max - Min) * 0.5f;
            FVector Axis{};
            float Radius = (Half.X + Half.Y + Half.Z) / 3.0f;
            float Reach = 0.0f;
            if (Source.Shape == EMeshCollisionShape::Capsule)
            {
                const float Long = FMath::Max(FMath::Max(Half.X, Half.Y), Half.Z);
                Axis = Long == Half.X ? FVector::Forward() : (Long == Half.Y ? FVector::Right() : FVector::Up());
                Radius = (Half.X + Half.Y + Half.Z - Long) * 0.5f;
                Reach = FMath::Max(Long - Radius, 0.0f);
            }
            const FVector Start = Center - Axis * Reach;
            const FVector End = Center + Axis * Reach;
            bRound = Radius > 0.0f;
            for (const FVector& Point : Source.Points)
            {
                const float Along = Reach > 0.0f ? FMath::Clamp(FVector::DotProduct(Point - Start, Axis) / (2.0f * Reach), 0.0f, 1.0f) : 0.0f;
                const float Distance = (Point - (Start + Axis * (2.0f * Reach * Along))).Length();
                bRound = bRound && FMath::Abs(Distance - Radius) <= Radius * RoundTolerance;
            }
            if (bRound)
            {
                Piece.Start = Node.TransformPosition(Start);
                Piece.End = Reach > 0.0f ? Node.TransformPosition(End) : Piece.Start;
                Piece.Radius = Radius * FMath::Min(FMath::Min(FMath::Abs(Node.Scale.X), FMath::Abs(Node.Scale.Y)), FMath::Abs(Node.Scale.Z));
            }
            else
            {
                FLog::Warning(LogPhysics3D, "The collision piece of the node '{}' of the mesh '{}' is not round enough to be a {}; it collides as its convex hull.", Name, Collision.Key.Id.ToString(), Source.Shape == EMeshCollisionShape::Sphere ? "ball" : "capsule");
            }
        }

        // A box or a hull, in the body's or part's space: a box's hull is exact at any turn
        if (!bRound)
        {
            TArray<FVector> Placed;
            for (const FVector& Point : Source.Points)
            {
                Placed.Add(Node.TransformPosition(Point));
            }
            Piece.Hull = MakeHull(Placed);
            if (Piece.Hull == nullptr)
            {
                FLog::Warning(LogPhysics3D, "The collision piece of the node '{}' of the mesh '{}' is flat; it is left out.", Name, Collision.Key.Id.ToString());
                continue;
            }
        }
        Collision.Pieces.Add(Piece);
    }
}

b3HullData* MPhysics3D::MakeHull(TArrayView<const FVector> Points)
{
    TArray<b3Vec3> Meters;
    for (const FVector& Point : Points)
    {
        Meters.Add(FBox3D::ToMeters(Point));
    }

    // A hull of many small faces can still have too many edges for Box3D; one of fewer corners then fits
    b3HullData* Hull = nullptr;
    for (int32 Corners = MaxHullCorners; Hull == nullptr && Corners >= MinHullCorners; Corners /= 2)
    {
        Hull = b3CreateHull(Meters.GetData(), Meters.Num(), Corners);
    }
    return Hull;
}

b3MeshData* MPhysics3D::MakeTriangles(const FMeshData& Mesh, int32 Part)
{
    // Only the corners the full mesh's triangles of the body or the part use, each once
    const TArray<int32> Triangles = FMeshes::GetFullTriangles(Mesh, Part);
    TArray<int32> Remap;
    Remap.SetNum(Mesh.Vertices.Num());
    for (int32& Index : Remap)
    {
        Index = IndexNone;
    }
    TArray<b3Vec3> Corners;
    TArray<int32> Indices;
    for (const int32 Triangle : Triangles)
    {
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const int32 Vertex = static_cast<int32>(Mesh.Indices[Triangle * 3 + Corner]);
            if (Remap[Vertex] == IndexNone)
            {
                Remap[Vertex] = Corners.Num();
                Corners.Add(FBox3D::ToMeters(Mesh.Vertices[Vertex].Position));
            }
            Indices.Add(Remap[Vertex]);
        }
    }

    // Corners split for their normals or texture are joined, so neighboring triangles share edges and a body slides across them smoothly
    b3MeshDef Definition{};
    Definition.vertices = Corners.GetData();
    Definition.indices = Indices.GetData();
    Definition.vertexCount = Corners.Num();
    Definition.triangleCount = Triangles.Num();
    Definition.weldVertices = true;
    Definition.weldTolerance = WeldTolerance;
    Definition.identifyEdges = true;
    return b3CreateMesh(&Definition, nullptr, 0);
}

MPhysics3D::FAssetCollision::FAssetCollision(FAssetCollision&& Other) noexcept
    : Key(Other.Key), Part(Other.Part), Mesh(MoveTemp(Other.Mesh)), Pieces(MoveTemp(Other.Pieces)), Hull(Other.Hull), Triangles(Other.Triangles), Wanted(Other.Wanted), Built(Other.Built)
{
    Other.Pieces.Clear();
    Other.Hull = nullptr;
    Other.Triangles = nullptr;
}

MPhysics3D::FAssetCollision& MPhysics3D::FAssetCollision::operator=(FAssetCollision&& Other) noexcept
{
    // What this held goes with Taken
    FAssetCollision Taken(MoveTemp(Other));
    Swap(Key, Taken.Key);
    Swap(Part, Taken.Part);
    Swap(Mesh, Taken.Mesh);
    Swap(Pieces, Taken.Pieces);
    Swap(Hull, Taken.Hull);
    Swap(Triangles, Taken.Triangles);
    Swap(Wanted, Taken.Wanted);
    Swap(Built, Taken.Built);
    return *this;
}

MPhysics3D::FAssetCollision::~FAssetCollision()
{
    for (const FCollisionPiece& Piece : Pieces)
    {
        if (Piece.Hull != nullptr)
        {
            b3DestroyHull(Piece.Hull);
        }
    }
    if (Hull != nullptr)
    {
        b3DestroyHull(Hull);
    }
    if (Triangles != nullptr)
    {
        b3DestroyMesh(Triangles);
    }
}

MPhysics3D::FMeshKey MPhysics3D::GetMeshKey(MEntity Entity, const FCollider3DComponent& Collider)
{
    // The part the entity draws moves with the entity, so its collision does too
    const FStaticMeshComponent* const Mesh = Entity.Find<FStaticMeshComponent>();
    const FAssetId Id = Collider.Mesh.IsValid() ? Collider.Mesh : (Mesh != nullptr ? Mesh->Mesh : FAssetId{});
    const bool bPart = Mesh != nullptr && Mesh->Mesh == Id && !Mesh->Part.IsEmpty();
    return {.Id = Id, .Part = bPart ? FMeshes::GetPartKey(Mesh->Part) : 0};
}

void MPhysics3D::ReportAsset(FMeshKey Key, MEntity Entity, FStringView Why)
{
    if (FailedAssets.Contains(Key))
    {
        return;
    }
    FailedAssets.Add(Key);
    FLog::Error(LogPhysics3D, "The collider of '{}' cannot use the asset '{}'. {}", Entity.GetName(), Key.Id.ToString(), Why);
}

void MPhysics3D::DrawDebug(MWorld& World, float FixedDeltaTime)
{
    // Contacts stay drawn a little while, so a bump that lasts one step can be seen
    for (int32 Index = RecentContacts.Num() - 1; Index >= 0; --Index)
    {
        RecentContacts[Index].TimeLeft -= FixedDeltaTime;
        if (RecentContacts[Index].TimeLeft <= 0.0f)
        {
            RecentContacts.RemoveAt(Index);
        }
    }
    for (const FContact3D& Contact : Contacts)
    {
        RecentContacts.Add({.Contact = Contact, .TimeLeft = ContactDrawTime});
    }
    MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }

    // A small cross where they touched, with a line along the direction from A to B
    if (Debug->IsShown(FPhysics3DDebug::Contacts))
    {
        for (const FRecentContact& Recent : RecentContacts)
        {
            const FVector Point = Recent.Contact.Point;
            for (const FVector Axis : {FVector::Forward(), FVector::Right(), FVector::Up()})
            {
                Debug->Line3D(FPhysics3DDebug::Contacts, Point - Axis * 6.0f, Point + Axis * 6.0f);
            }
            Debug->Line3D(FPhysics3DDebug::Contacts, Point, Point + Recent.Contact.Normal * 30.0f);
        }
    }

    // Each moving body's velocity, as the way it goes in a quarter of a second
    if (Debug->IsShown(FPhysics3DDebug::Velocities))
    {
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type != EBody3DType::Static)
            {
                Debug->Line3D(FPhysics3DDebug::Velocities, Body.Transform.Location, Body.Transform.Location + Body.Settings->Velocity * 0.25f);
            }
        }
    }
}
