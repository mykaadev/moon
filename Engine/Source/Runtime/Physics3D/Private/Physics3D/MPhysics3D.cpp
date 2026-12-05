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

static constexpr FLogCategory LogPhysics3D{"Physics3D"};

/** The most corners a convex hull keeps; a rounded hull of this many corners stays within Box3D's limit of 255 half edges */
static constexpr int32 MaxHullCorners = 40;

/** The fewest corners a convex hull is tried with, when a hull of more corners has too many edges */
static constexpr int32 MinHullCorners = 8;

/** The shortest capsule, from the center of one end to the other, in centimeters; a shorter one is a sphere */
static constexpr float MinCapsuleLength = 1.0f;

/** The most lines a height field's outline draws across it each way */
static constexpr int32 MaxOutlineLines = 32;

void MPhysics3D::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FBody3DComponent>();
    Types.Register<FCollider3DComponent>();
    Types.Register<FWheel3DComponent>();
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
}

MPhysics3D::~MPhysics3D()
{
    // The shapes use the height fields until the world is gone; the hulls were copied into it
    b3DestroyWorld(b3LoadWorldId(WorldId));
    for (FBody& Body : Bodies)
    {
        if (Body.HeightField != nullptr)
        {
            b3DestroyHeightField(Body.HeightField);
        }
    }
    for (auto& [Id, Hull] : Hulls)
    {
        if (Hull.Shape != nullptr)
        {
            b3DestroyHull(Hull.Shape);
        }
    }
}

void MPhysics3D::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World);
    b3World_Step(b3LoadWorldId(WorldId), FixedDeltaTime, SubStepCount);
    ENGINE_TRACE_COUNTER("Physics3D.AwakeBodies", b3World_GetAwakeBodyCount(b3LoadWorldId(WorldId)));
    Tasks.Clear();
    WriteToEntities();
    ReadEvents();
    DrawDebug(World, FixedDeltaTime);
    FireEvents(World);
}

void MPhysics3D::OnEditUpdate(MWorld& World, float)
{
    TakeFromEntities(World);
}

bool MPhysics3D::HasSameSettings(const FBody3DComponent& A, const FBody3DComponent& B)
{
    return A.Type == B.Type && A.LinearDamping == B.LinearDamping && A.AngularDamping == B.AngularDamping && A.GravityScale == B.GravityScale && A.bFixedRotation == B.bFixedRotation && A.bBullet == B.bBullet;
}

bool MPhysics3D::HasSameJoint(const FWheel3DComponent& A, const FWheel3DComponent& B)
{
    FWheel3DComponent Steered = B;
    Steered.MotorSpeed = A.MotorSpeed;
    Steered.MaxMotorTorque = A.MaxMotorTorque;
    Steered.SteeringAngle = A.SteeringAngle;
    return A == Steered;
}

int32 MPhysics3D::GetDepth(MEntity Entity)
{
    int32 Depth = 0;
    for (MEntity Parent = Entity.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
    {
        ++Depth;
    }
    return Depth;
}

void MPhysics3D::TakeFromEntities(MWorld& World)
{
    // The scene's gravity
    const FVector WantedGravity = FScene::GetSettings<FPhysics3DSettings>(World).Gravity;
    if (WantedGravity != Gravity)
    {
        Gravity = WantedGravity;
        b3World_SetGravity(b3LoadWorldId(WorldId), FBox3D::ToMeters(Gravity));
    }

    // Each entity that wants a body, in the world's order: bodies first, then colliders alone. An
    // editor's world leaves out generated entities, so its rays meet only what the scene saves
    for (FBody& Body : Bodies)
    {
        Body.bWanted = false;
    }
    World.Each<FBody3DComponent, FTransformComponent>(
        [this](MEntity Entity, const FBody3DComponent&, const FTransformComponent&)
        {
            TakeEntity(Entity);
        });
    World.Each<FCollider3DComponent, FTransformComponent>(
        [this](MEntity Entity, const FCollider3DComponent&, const FTransformComponent&)
        {
            if (!Entity.Has<FBody3DComponent>())
            {
                TakeEntity(Entity);
            }
        });

    // The bodies whose entity is gone, is switched off, or no longer has a body or a collider
    TArray<FBody> Kept;
    BodyIndices.Clear();
    for (FBody& Body : Bodies)
    {
        if (!Body.bWanted)
        {
            DestroyBody(Body);
            continue;
        }
        BodyIndices.Add(Body.Entity.GetNumber(), Kept.Num());
        Kept.Add(MoveTemp(Body));
    }
    Bodies = MoveTemp(Kept);
    TakeWheels();
}

void MPhysics3D::TakeEntity(MEntity Entity)
{
    if (!Entity.IsActive() || (Entity.GetWorld()->GetKind() == EWorldKind::Edit && Entity.Has<FGeneratedComponent>()))
    {
        return;
    }
    const FBody3DComponent* const Settings = Entity.Find<FBody3DComponent>();
    const FCollider3DComponent* const Collider = Entity.Find<FCollider3DComponent>();
    const FTransform Placed = Entity.ComputeWorldTransform();
    const bool bWheel = Entity.Has<FWheel3DComponent>();

    // A body whose settings, collider or wheel changed is made again; a convex hull also follows the scale
    const int32* const Index = BodyIndices.Find(Entity.GetNumber());
    FBody* Body = Index != nullptr && Bodies[*Index].Entity == Entity ? &Bodies[*Index] : nullptr;
    if (Body != nullptr)
    {
        const bool bSameSettings = Body->Settings.IsSet() == (Settings != nullptr) && (Settings == nullptr || HasSameSettings(*Body->Settings, *Settings)) && Body->bWheel == bWheel;
        const bool bSameCollider = Body->Collider.IsSet() == (Collider != nullptr) && (Collider == nullptr || *Body->Collider == *Collider);
        const bool bSameScale = Collider == nullptr || Collider->Shape != ECollider3DShape::ConvexHull || Body->Scale == Placed.Scale;
        if (!bSameSettings || !bSameCollider || !bSameScale)
        {
            DestroyBody(*Body);
            MakeBody(*Body, Placed);
        }
    }
    else
    {
        BodyIndices.Add(Entity.GetNumber(), Bodies.Num());
        FBody Made;
        Made.Entity = Entity;
        Bodies.Add(MoveTemp(Made));
        Body = &Bodies.Last();
        MakeBody(*Body, Placed);
    }
    Body->bWanted = true;

    // What gameplay changed since the last step: a transform moves the body at once, a velocity steers it
    const b3BodyId Id = b3LoadBodyId(Body->BodyId);
    if (Placed.Location != Body->Transform.Location || Placed.Rotation != Body->Transform.Rotation)
    {
        const b3WorldTransform Where = FBox3D::GetBodyPlacement(Origin, Placed, Body->Collider);
        b3Body_SetTransform(Id, Where.p, Where.q);
        Body->Transform = Placed;
    }
    if (Settings != nullptr && Settings->Velocity != Body->Velocity)
    {
        b3Body_SetLinearVelocity(Id, FBox3D::ToMeters(Settings->Velocity));
        Body->Velocity = Settings->Velocity;
    }
    if (Settings != nullptr && Settings->AngularVelocity != Body->AngularVelocity)
    {
        b3Body_SetAngularVelocity(Id, FBox3D::ToRadians(Settings->AngularVelocity));
        Body->AngularVelocity = Settings->AngularVelocity;
    }
}

void MPhysics3D::MakeBody(FBody& Body, const FTransform& WorldTransform)
{
    const FBody3DComponent* const Settings = Body.Entity.Find<FBody3DComponent>();
    const FCollider3DComponent* const Collider = Body.Entity.Find<FCollider3DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
    Body.Collider = Collider != nullptr ? TOptional<FCollider3DComponent>(*Collider) : TOptional<FCollider3DComponent>();
    Body.bWheel = Body.Entity.Has<FWheel3DComponent>();
    Body.Scale = WorldTransform.Scale;
    Body.Transform = WorldTransform;
    Body.Velocity = Settings != nullptr ? Settings->Velocity : FVector{};
    Body.AngularVelocity = Settings != nullptr ? Settings->AngularVelocity : FVector{};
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
    Body.ShapeId = 0;
    Body.JointId = 0;
    Body.JointParentId = 0;
    Body.Wheel = TOptional<FWheel3DComponent>();
    Body.Outline.Clear();
    if (Collider != nullptr)
    {
        MakeShape(Body, *Collider);
    }
}

void MPhysics3D::MakeShape(FBody& Body, const FCollider3DComponent& Collider)
{
    // Every shape reports what it touches, and every shape but a height field is noticed by sensors: Box3D cannot test a sensor against one
    b3ShapeDef Shape = b3DefaultShapeDef();
    Shape.density = Collider.Density;
    Shape.baseMaterial.friction = Collider.Friction;
    Shape.baseMaterial.restitution = Collider.Restitution;
    Shape.isSensor = Collider.bSensor;
    Shape.enableSensorEvents = Collider.Shape != ECollider3DShape::HeightField;
    Shape.enableContactEvents = !Collider.bSensor;
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const b3Vec3 Offset = FBox3D::ToMeters(Collider.Offset);
    const float HalfLength = (Collider.Height * 0.5f - Collider.Radius) / CentimetersPerMeter;
    switch (Collider.Shape)
    {
        case ECollider3DShape::Sphere:
        {
            const b3Sphere Sphere{.center = Offset, .radius = Collider.Radius / CentimetersPerMeter};
            Body.ShapeId = b3StoreShapeId(b3CreateSphereShape(Id, &Shape, &Sphere));
            return;
        }
        case ECollider3DShape::Box:
        {
            const FVector Half = Collider.Size * (0.5f / CentimetersPerMeter);
            const b3BoxHull Box = b3MakeOffsetBoxHull(Half.X, Half.Y, Half.Z, Offset);
            Body.ShapeId = b3StoreShapeId(b3CreateHullShape(Id, &Shape, &Box.base));
            return;
        }
        case ECollider3DShape::Capsule:
        {
            // A capsule no taller than its width is a sphere
            if (HalfLength * 2.0f * CentimetersPerMeter < MinCapsuleLength)
            {
                const b3Sphere Sphere{.center = Offset, .radius = Collider.Radius / CentimetersPerMeter};
                Body.ShapeId = b3StoreShapeId(b3CreateSphereShape(Id, &Shape, &Sphere));
                return;
            }
            const b3Capsule Capsule{.center1 = {Offset.x, Offset.y, Offset.z - HalfLength}, .center2 = {Offset.x, Offset.y, Offset.z + HalfLength}, .radius = Collider.Radius / CentimetersPerMeter};
            Body.ShapeId = b3StoreShapeId(b3CreateCapsuleShape(Id, &Shape, &Capsule));
            return;
        }
        case ECollider3DShape::ConvexHull:
        {
            const b3HullData* const Hull = FindHull(Collider.Mesh, Body.Entity);
            if (Hull == nullptr)
            {
                return;
            }
            const b3Transform Moved{.p = Offset, .q = b3Quat_identity};
            const b3ShapeId Made = b3CreateTransformedHullShape(Id, &Shape, Hull, Moved, {Body.Scale.X, Body.Scale.Y, Body.Scale.Z});
            if (B3_IS_NULL(Made))
            {
                // Only this entity's scale is wrong; other entities may use the mesh
                FLog::Error(LogPhysics3D, "The convex hull of '{}' is flat at the entity's scale. Give the entity a scale above zero on every axis.", Body.Entity.GetName());
                return;
            }
            Body.ShapeId = b3StoreShapeId(Made);

            // Each edge of the hull as it is on the body, once: a half-edge and its twin are the same edge
            const b3HullData* const Placed = b3Shape_GetHull(Made);
            const b3Vec3* const Points = b3GetHullPoints(Placed);
            const b3HullHalfEdge* const Edges = b3GetHullEdges(Placed);
            for (int32 Edge = 0; Edge < Placed->edgeCount; ++Edge)
            {
                if (Edge < Edges[Edge].twin)
                {
                    Body.Outline.Add(FBox3D::FromMeters(Points[Edges[Edge].origin]));
                    Body.Outline.Add(FBox3D::FromMeters(Points[Edges[Edges[Edge].twin].origin]));
                }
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
                ReportAsset(Collider.HeightMap, Body.Entity, "A height field needs an image of at least 2 by 2 pixels, and a Height Range whose Y is above its X.");
                return;
            }

            // The field's own x axis runs down the image's rows, toward +X, and its z axis along
            // each row, toward -Y; a row of the field along z is a column of the image
            const auto HeightAt = [Map, Lowest, Highest](int32 Row, int32 Column)
            {
                return Lowest + (Highest - Lowest) * static_cast<float>(Map->Pixels[Row * Map->Width + Column]) / 65535.0f;
            };
            TArray<float> Heights;
            Heights.SetNum(Map->Height * Map->Width);
            for (int32 Column = 0; Column < Map->Width; ++Column)
            {
                for (int32 Row = 0; Row < Map->Height; ++Row)
                {
                    Heights[Column * Map->Height + Row] = HeightAt(Row, Column) / CentimetersPerMeter;
                }
            }
            const FVector2 Cell{Collider.Size.X / static_cast<float>(Map->Height - 1), Collider.Size.Y / static_cast<float>(Map->Width - 1)};
            b3HeightFieldDef Field{};
            Field.heights = Heights.GetData();
            Field.scale = {Cell.X / CentimetersPerMeter, 1.0f, Cell.Y / CentimetersPerMeter};
            Field.countX = Map->Height;
            Field.countZ = Map->Width;
            Field.globalMinimumHeight = Lowest / CentimetersPerMeter;
            Field.globalMaximumHeight = Highest / CentimetersPerMeter;
            Body.HeightField = b3CreateHeightField(&Field);
            Body.ShapeId = b3StoreShapeId(b3CreateHeightFieldShape(Id, &Shape, Body.HeightField));

            // A coarse grid of lines over the ground, in the entity's space
            const int32 RowStep = FMath::Max((Map->Height - 1) / MaxOutlineLines, 1);
            const int32 ColumnStep = FMath::Max((Map->Width - 1) / MaxOutlineLines, 1);
            const auto PointAt = [&Collider, Cell, &HeightAt](int32 Row, int32 Column)
            {
                return Collider.Offset + FVector{-Collider.Size.X * 0.5f + Cell.X * static_cast<float>(Row), Collider.Size.Y * 0.5f - Cell.Y * static_cast<float>(Column), HeightAt(Row, Column)};
            };
            for (int32 Row = 0; Row < Map->Height; Row += RowStep)
            {
                for (int32 Column = 0; Column + ColumnStep < Map->Width; Column += ColumnStep)
                {
                    Body.Outline.Add(PointAt(Row, Column));
                    Body.Outline.Add(PointAt(Row, Column + ColumnStep));
                }
            }
            for (int32 Column = 0; Column < Map->Width; Column += ColumnStep)
            {
                for (int32 Row = 0; Row + RowStep < Map->Height; Row += RowStep)
                {
                    Body.Outline.Add(PointAt(Row, Column));
                    Body.Outline.Add(PointAt(Row + RowStep, Column));
                }
            }
            return;
        }
    }
}

void MPhysics3D::DestroyBody(FBody& Body)
{
    // Destroying a body also destroys its joints, and those of the wheels it holds
    if (b3Body_IsValid(b3LoadBodyId(Body.BodyId)))
    {
        b3DestroyBody(b3LoadBodyId(Body.BodyId));
    }
    if (Body.HeightField != nullptr)
    {
        b3DestroyHeightField(Body.HeightField);
        Body.HeightField = nullptr;
    }
    Body.JointId = 0;
    for (int32 Index = Touching.Num() - 1; Index >= 0; --Index)
    {
        if (Touching[Index].A == Body.Entity || Touching[Index].B == Body.Entity)
        {
            Touching.RemoveAt(Index);
        }
    }
}

void MPhysics3D::TakeWheels()
{
    // The joint's frame on the parent: it springs along x, the parent's up axis, and turns about z, its right axis
    const b3Matrix3 Axes{.cx = {0.0f, 0.0f, 1.0f}, .cy = {1.0f, 0.0f, 0.0f}, .cz = {0.0f, 1.0f, 0.0f}};
    const b3Quat FrameOnParent = b3MakeQuatFromMatrix(&Axes);
    const b3WorldId World = b3LoadWorldId(WorldId);
    for (FBody& Body : Bodies)
    {
        const FWheel3DComponent* const Wheel = Body.Entity.Find<FWheel3DComponent>();
        const FBody* const Parent = FindBody(Body.Entity.GetParent());
        const bool bWanted = Wheel != nullptr && Parent != nullptr && Body.ShapeId != 0 && Body.Settings.IsSet() && Body.Settings->Type == EBody3DType::Dynamic;
        const b3JointId Joint = b3LoadJointId(Body.JointId);
        bool bAlive = Body.JointId != 0 && b3Joint_IsValid(Joint);
        if (bAlive && (!bWanted || Body.JointParentId != Parent->BodyId || !HasSameJoint(*Body.Wheel, *Wheel)))
        {
            b3DestroyJoint(Joint, true);
            bAlive = false;
        }
        if (!bWanted)
        {
            Body.JointId = 0;
            Body.Wheel = TOptional<FWheel3DComponent>();
            continue;
        }

        const float Travel = Wheel->SuspensionFrequency > 0.0f ? Wheel->SuspensionTravel / CentimetersPerMeter : 0.0f;
        const float MaxSteering = FMath::DegreesToRadians(Wheel->MaxSteeringAngle);
        const float Steering = FMath::Clamp(FMath::DegreesToRadians(Wheel->SteeringAngle), -MaxSteering, MaxSteering);
        if (bAlive)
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
            continue;
        }

        // The wheel's frame lines up with the parent's where the wheel is now
        const FTransform& ParentPlaced = Parent->Transform;
        const FTransform& WheelPlaced = Body.Transform;
        b3WheelJointDef Definition = b3DefaultWheelJointDef();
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
        Body.JointId = b3StoreJointId(b3CreateWheelJoint(World, &Definition));
        Body.JointParentId = Parent->BodyId;
        Body.Wheel = *Wheel;
    }
}

void MPhysics3D::WriteToEntities()
{
    // Only the bodies that moved in the step, parents before their children, so a child's
    // place is made relative to where its parent is now
    const b3BodyEvents Moves = b3World_GetBodyEvents(b3LoadWorldId(WorldId));
    TArray<int32> Moved;
    TArray<int32> Depths;
    for (int32 Event = 0; Event < Moves.moveCount; ++Event)
    {
        const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(Moves.moveEvents[Event].userData));
        if (Index != nullptr && Bodies[*Index].Settings.IsSet() && Bodies[*Index].Settings->Type != EBody3DType::Static)
        {
            Moved.Add(*Index);
            Depths.Add(GetDepth(Bodies[*Index].Entity));
        }
    }
    TArray<int32> Order;
    for (int32 Index = 0; Index < Moved.Num(); ++Index)
    {
        Order.Add(Index);
    }
    Order.StableSort([&Depths](int32 Left, int32 Right)
    {
        return Depths[Left] < Depths[Right];
    });

    for (const int32 Entry : Order)
    {
        FBody& Body = Bodies[Moved[Entry]];
        const b3BodyId Id = b3LoadBodyId(Body.BodyId);

        // The body's place in the world, made local to the parent when there is one
        FTransform Local;
        FTransform Placed = Body.Entity.ComputeWorldTransform();
        const b3WorldTransform Where = b3Body_GetTransform(Id);
        Placed.Location = FBox3D::FromPosition(Origin, Where.p);
        Placed.Rotation = FBox3D::FromQuat(Where.q);
        const MEntity Parent = Body.Entity.GetParent();
        if (Parent.IsValid() && Parent.Has<FTransformComponent>())
        {
            Local = Placed.GetRelativeTo(Parent.ComputeWorldTransform());
        }
        else
        {
            Local = Placed;
        }

        // A body at rest changes nothing, so the change lists hear only of the bodies that moved
        if (!(Body.Entity.Get<FTransformComponent>().Local == Local))
        {
            Body.Entity.Edit<FTransformComponent>().Local = Local;
        }
        if (Parent.IsValid() && Parent.Has<FTransformComponent>())
        {
            Placed = Body.Entity.ComputeWorldTransform();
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
        Body.Velocity = Velocity;
        Body.AngularVelocity = AngularVelocity;
    }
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

void MPhysics3D::SetTouching(MEntity A, MEntity B, bool bTouching)
{
    for (int32 Index = 0; Index < Touching.Num(); ++Index)
    {
        const FContact3D& Pair = Touching[Index];
        if ((Pair.A == A && Pair.B == B) || (Pair.A == B && Pair.B == A))
        {
            if (!bTouching)
            {
                Ended.Add(Pair);
                Touching.RemoveAt(Index);
            }
            return;
        }
    }
    if (bTouching)
    {
        Touching.Add({.A = A, .B = B, .Point = FVector{}, .Normal = FVector{}});
    }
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
        const MEntity A = FindShapeEntity(b3StoreShapeId(Event.shapeIdA));
        const MEntity B = FindShapeEntity(b3StoreShapeId(Event.shapeIdB));
        if (!A.IsValid() || !B.IsValid())
        {
            continue;
        }

        // Where they touch: the first point of the contact, or between the two bodies when it has none
        const b3Pos CenterA = b3Body_GetPosition(b3Shape_GetBody(Event.shapeIdA));
        const b3Pos CenterB = b3Body_GetPosition(b3Shape_GetBody(Event.shapeIdB));
        b3Pos Point = b3OffsetPos(CenterA, b3MulSV(0.5f, b3SubPos(CenterB, CenterA)));
        b3Vec3 Normal = b3Normalize(b3SubPos(CenterB, CenterA));
        if (b3Contact_IsValid(Event.contactId))
        {
            const b3ContactData Data = b3Contact_GetData(Event.contactId);
            if (Data.manifoldCount > 0 && Data.manifolds[0].pointCount > 0)
            {
                const b3Pos Center = b3Body_GetWorldCenterOfMass(b3Shape_GetBody(Data.shapeIdA));
                Point = b3OffsetPos(Center, Data.manifolds[0].points[0].anchorA);
                Normal = B3_ID_EQUALS(Data.shapeIdA, Event.shapeIdA) ? Data.manifolds[0].normal : b3Neg(Data.manifolds[0].normal);
            }
        }
        Contacts.Add({.A = A, .B = B, .Point = FBox3D::FromPosition(Origin, Point), .Normal = FBox3D::FromDirection(Normal)});
        SetTouching(A, B, true);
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
        if (Sensor.IsValid() && Visitor.IsValid())
        {
            const b3Pos SensorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.sensorShapeId));
            const b3Pos VisitorCenter = b3Body_GetPosition(b3Shape_GetBody(Event.visitorShapeId));
            Contacts.Add({.A = Sensor, .B = Visitor, .Point = FBox3D::FromPosition(Origin, VisitorCenter), .Normal = FBox3D::FromDirection(b3Normalize(b3SubPos(VisitorCenter, SensorCenter)))});
            SetTouching(Sensor, Visitor, true);
        }
    }
    for (int32 Index = 0; Index < Sensors.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].sensorShapeId)), FindShapeEntity(b3StoreShapeId(Sensors.endEvents[Index].visitorShapeId)), false);
    }
}

void MPhysics3D::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them; an entity a call destroyed hears nothing more
    const TArray<FContact3D> Began(Contacts);
    for (const FContact3D& Contact : Began)
    {
        if (FBody3DEvents* const Events = Contact.A.FindToEdit<FBody3DEvents>(); Events != nullptr && Contact.B.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch3D{.Other = Contact.B, .Point = Contact.Point, .Normal = Contact.Normal});
        }
        if (FBody3DEvents* const Events = Contact.B.FindToEdit<FBody3DEvents>(); Events != nullptr && Contact.A.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch3D{.Other = Contact.A, .Point = Contact.Point, .Normal = -Contact.Normal});
        }
    }
    const TArray<FContact3D> Stopped(Ended);
    for (const FContact3D& Pair : Stopped)
    {
        if (FBody3DEvents* const Events = Pair.A.FindToEdit<FBody3DEvents>(); Events != nullptr && Pair.B.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.B);
        }
        if (FBody3DEvents* const Events = Pair.B.FindToEdit<FBody3DEvents>(); Events != nullptr && Pair.A.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.A);
        }
    }
}

bool MPhysics3D::IsTouching(MEntity A, MEntity B) const
{
    for (const FContact3D& Pair : Touching)
    {
        if ((Pair.A == A && Pair.B == B) || (Pair.A == B && Pair.B == A))
        {
            return true;
        }
    }
    return false;
}

TArray<MEntity> MPhysics3D::GetTouching(MEntity Entity) const
{
    TArray<MEntity> Found;
    for (const FContact3D& Pair : Touching)
    {
        if (Pair.A == Entity)
        {
            Found.Add(Pair.B);
        }
        else if (Pair.B == Entity)
        {
            Found.Add(Pair.A);
        }
    }
    return Found;
}

TOptional<FHit3D> MPhysics3D::CastRay(const FVector& From, const FVector& To, MEntity Ignored) const
{
    FBox3D::FCast Cast;
    const FBody* const Skipped = FindBody(Ignored);
    Cast.IgnoredBody = Skipped != nullptr ? Skipped->BodyId : 0;
    const FVector Path = To - From;
    b3World_CastRay(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, From), FBox3D::ToMeters(Path), b3DefaultQueryFilter(), &FBox3D::OnCastHit, &Cast);
    const MEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : MEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    return FHit3D{.Entity = Entity, .Point = FBox3D::FromPosition(Origin, Cast.Point), .Normal = FBox3D::FromDirection(Cast.Normal), .Distance = Path.Length() * Cast.Fraction};
}

TOptional<FHit3D> MPhysics3D::CastSphere(const FVector& From, const FVector& To, float Radius, MEntity Ignored) const
{
    FBox3D::FCast Cast;
    const FBody* const Skipped = FindBody(Ignored);
    Cast.IgnoredBody = Skipped != nullptr ? Skipped->BodyId : 0;
    const FVector Path = To - From;
    const b3Vec3 Center{0.0f, 0.0f, 0.0f};
    const b3ShapeProxy Ball{.points = &Center, .count = 1, .radius = Radius / CentimetersPerMeter};
    b3World_CastShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, From), &Ball, FBox3D::ToMeters(Path), b3DefaultQueryFilter(), &FBox3D::OnCastHit, &Cast);
    const MEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : MEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    return FHit3D{.Entity = Entity, .Point = FBox3D::FromPosition(Origin, Cast.Point), .Normal = FBox3D::FromDirection(Cast.Normal), .Distance = Path.Length() * Cast.Fraction};
}

TArray<MEntity> MPhysics3D::OverlapSphere(const FVector& Center, float Radius) const
{
    const b3Vec3 Middle{0.0f, 0.0f, 0.0f};
    const b3ShapeProxy Ball{.points = &Middle, .count = 1, .radius = Radius / CentimetersPerMeter};
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, Center), &Ball, b3DefaultQueryFilter(), &FBox3D::OnOverlap, &Shapes);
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

TArray<MEntity> MPhysics3D::OverlapBox(const FVector& Center, const FVector& Size, const FQuat& Rotation) const
{
    // The box's eight corners, around its center
    b3Vec3 Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const FVector Half{(Corner & 1) != 0 ? Size.X * 0.5f : -Size.X * 0.5f, (Corner & 2) != 0 ? Size.Y * 0.5f : -Size.Y * 0.5f, (Corner & 4) != 0 ? Size.Z * 0.5f : -Size.Z * 0.5f};
        Corners[Corner] = FBox3D::ToMeters(Rotation.RotateVector(Half));
    }
    const b3ShapeProxy Box{.points = Corners, .count = 8, .radius = 0.0f};
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, Center), &Box, b3DefaultQueryFilter(), &FBox3D::OnOverlap, &Shapes);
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

float MPhysics3D::GetWheelSpinSpeed(MEntity Wheel) const
{
    const FBody* const Body = FindBody(Wheel);
    if (Body == nullptr || Body->JointId == 0 || !b3Joint_IsValid(b3LoadJointId(Body->JointId)))
    {
        return 0.0f;
    }
    return FMath::RadiansToDegrees(b3WheelJoint_GetSpinSpeed(b3LoadJointId(Body->JointId)));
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

TArrayView<const FVector> MPhysics3D::GetOutline(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? TArrayView<const FVector>(Body->Outline.GetData(), Body->Outline.Num()) : TArrayView<const FVector>();
}

const FGrayImage* MPhysics3D::FindHeightMap(FAssetId Id, MEntity Entity)
{
    if (Loader == nullptr)
    {
        ReportAsset(Id, Entity, "The physics has no asset loader.");
        return nullptr;
    }
    const TResult<TSharedPtr<const FGrayImage>> Loaded = Loader->LoadHeightMap(Id);
    if (Loaded.IsError())
    {
        ReportAsset(Id, Entity, Loaded.GetError().Message);
        return nullptr;
    }

    // Holding the heights keeps them loaded; a reloaded image is a new copy, whose problems are reported anew
    TSharedPtr<const FGrayImage>& Held = HeightMaps.FindOrAdd(Id);
    if (Held != Loaded.GetValue())
    {
        Held = Loaded.GetValue();
        FailedAssets.Remove(Id);
    }
    return Held.Get();
}

const b3HullData* MPhysics3D::FindHull(FAssetId Id, MEntity Entity)
{
    if (Loader == nullptr)
    {
        ReportAsset(Id, Entity, "The physics has no asset loader.");
        return nullptr;
    }

    // The mesh as it is now: while a reload runs, the copy read before
    TSharedPtr<const FMeshData> Mesh = Loader->FindMeshData(Id);
    if (!Mesh.IsValid())
    {
        const TResult<TSharedPtr<const FMeshData>> Loaded = Loader->LoadMeshData(Id);
        if (Loaded.IsError())
        {
            ReportAsset(Id, Entity, Loaded.GetError().Message);
            return nullptr;
        }
        Mesh = Loaded.GetValue();
    }

    // A hull, or its failure, holds while the mesh is the same copy. Bodies keep their own copy of the hull
    FAssetHull& Hull = Hulls.FindOrAdd(Id);
    if (Hull.Mesh == Mesh)
    {
        return Hull.Shape;
    }
    if (Hull.Shape != nullptr)
    {
        b3DestroyHull(Hull.Shape);
        Hull.Shape = nullptr;
    }
    Hull.Mesh = Mesh;
    FailedAssets.Remove(Id);
    TArray<b3Vec3> Points;
    for (const FVector& Point : FMeshes::GetFullMeshPoints(*Mesh))
    {
        Points.Add(FBox3D::ToMeters(Point));
    }

    // A hull of many small faces can still have too many edges for Box3D; one of fewer corners then fits
    for (int32 Corners = MaxHullCorners; Hull.Shape == nullptr && Corners >= MinHullCorners; Corners /= 2)
    {
        Hull.Shape = b3CreateHull(Points.GetData(), Points.Num(), Corners);
    }
    if (Hull.Shape == nullptr)
    {
        ReportAsset(Id, Entity, "Its points lie on a plane or a line, or there are fewer than four.");
    }
    return Hull.Shape;
}

void MPhysics3D::ReportAsset(FAssetId Id, MEntity Entity, FStringView Why)
{
    if (FailedAssets.Contains(Id))
    {
        return;
    }
    FailedAssets.Add(Id);
    FLog::Error(LogPhysics3D, "The collider of '{}' cannot use the asset '{}'. {}", Entity.GetName(), Id.ToString(), Why);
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
                Debug->Line3D(FPhysics3DDebug::Velocities, Body.Transform.Location, Body.Transform.Location + Body.Velocity * 0.25f);
            }
        }
    }
}
