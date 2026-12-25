#include "Physics3D/MPhysics3D.h"

#include "Assets/MAssetLoader.h"
#include "Debug/MDebugCategories.h"
#include "Jobs/MJobSystem.h"
#include "Profiling/Library/FTrace.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugDraw.h"
#include "Physics3D/Library/FBox3D.h"
#include "Physics3D/Library/FPhysics3DDebug.h"
#include "Physics3D/MPhysics3DCollisions.h"
#include "Scenes/Library/FScene.h"

#include <box3d/box3d.h>

void MPhysics3D::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Physics;
    Type.UsedWith = {&FReflection::GetStruct<FBody3DComponent>(), &FReflection::GetStruct<FCollider3DComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MPhysics3D>(MoveTemp(Type));
}

MPhysics3D::MPhysics3D()
{
    LayerNames.Add("Default");
}

void MPhysics3D::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Collisions = MakeUnique<MCollisions>(Jobs, Session.FindSubsystem<MAssetLoader>());
    MakePhysicsWorld();
}

void MPhysics3D::MakePhysicsWorld()
{
    b3WorldDef Definition = b3DefaultWorldDef();
    Definition.gravity = b3Vec3(0.0f, 0.0f, 0.0f);
    Definition.enableContinuous = true;

    // Box3D splits its step into one task per worker. Each runs once: on the job system, or at once when the step is small
    if (Jobs != nullptr && Jobs->GetWorkerCount() > 0)
    {
        Definition.workerCount = static_cast<uint32_t>(Jobs->GetWorkerCount() + 1);
        Definition.userTaskContext = this;
        Definition.enqueueTask = [](b3TaskCallback* Task, void* TaskContext, void* UserContext, const char*) -> void*
        {
            MPhysics3D& Physics = *static_cast<MPhysics3D*>(UserContext);
            if (!Physics.bSplitsStep)
            {
                Task(TaskContext);
                return nullptr;
            }
            return Physics.Jobs->StartTask([Task, TaskContext]()
            {
                Task(TaskContext);
            }, Physics.Tasks);
        };
        Definition.finishTask = [](void* UserTask, void* UserContext)
        {
            static_cast<MPhysics3D*>(UserContext)->Jobs->WaitOwn(*static_cast<FJobHandle*>(UserTask));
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
    // The shapes use the height fields and mesh triangles until the world is gone
    b3DestroyWorld(b3LoadWorldId(WorldId));
    for (FBody& Body : Bodies)
    {
        if (Body.HeightField != nullptr)
        {
            b3DestroyHeightField(Body.HeightField);
        }
    }
}

void MPhysics3D::StepPhysicsWorld(float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("Physics3D.Step");
    const b3WorldId World = b3LoadWorldId(WorldId);
    bSplitsStep = b3World_GetAwakeBodyCount(World) + b3World_GetCounters(World).awakeContactCount >= WorkToSplit;
    const uint64 Start = FTrace::Now();
    b3World_Step(World, FixedDeltaTime, SubStepCount);
    Tasks.Clear();

    // Box3D times its parts itself
    const b3Profile Profile = b3World_GetProfile(World);
    const FTracePart Parts[] = {
        FTracePart("Physics3D.Pairs", Profile.pairs),
        FTracePart("Physics3D.Collide", Profile.collide),
        FTracePart("Physics3D.Solve", Profile.solve),
        FTracePart("Physics3D.Constraints", Profile.solverSetup + Profile.constraints, 1),
        FTracePart("Physics3D.Move", Profile.transforms, 1),
        FTracePart("Physics3D.Sensors", Profile.sensors),
    };
    FTrace::AddParts(Start, Parts);
    ENGINE_TRACE_COUNTER("Physics3D.Shapes", b3World_GetCounters(World).shapeCount);
    ENGINE_TRACE_COUNTER("Physics3D.AwakeBodies", b3World_GetAwakeBodyCount(World));
    ENGINE_TRACE_COUNTER("Physics3D.AwakeContacts", b3World_GetCounters(World).awakeContactCount);
}

void MPhysics3D::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World, FixedDeltaTime);
    ApplyPushes();
    if (bHeightFieldsDestroyed)
    {
        bHeightFieldsDestroyed = false;
        Collisions->ReleaseHeightMaps(Bodies);
    }
    StepPhysicsWorld(FixedDeltaTime);
    WriteToEntities();
    ReadEvents();
    DrawDebug(World);
    FireEvents(World);
}

void MPhysics3D::OnEditUpdate(MWorld& World, float)
{
    TakeFromEntities(World, 0.0f);
    if (bHeightFieldsDestroyed)
    {
        bHeightFieldsDestroyed = false;
        Collisions->ReleaseHeightMaps(Bodies);
    }
}

void MPhysics3D::Prepare(TArrayView<const MEntity> Entities)
{
    Collisions->Prepare(Entities);
}

void MPhysics3D::TakeFromEntities(MWorld& World, float StepTime)
{
    ENGINE_TRACE_SCOPE("Physics3D.Take");

    // The scene's gravity and speed limit
    const FPhysics3DSettings Settings = FScene::GetSettings<FPhysics3DSettings>(World);
    if (Settings.Gravity != Gravity)
    {
        Gravity = Settings.Gravity;
        b3World_SetGravity(b3LoadWorldId(WorldId), FBox3D::ToMeters(Gravity));

        // Box3D wakes nothing for a new gravity, so what it pulls would hang where it sleeps
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type == EBody3DType::Dynamic && Body.Settings->GravityScale != 0.0f)
            {
                b3Body_SetAwake(b3LoadBodyId(Body.BodyId), true);
            }
        }
    }
    if (Settings.MaxSpeed != MaxSpeed)
    {
        MaxSpeed = Settings.MaxSpeed;
        b3World_SetMaximumLinearSpeed(b3LoadWorldId(WorldId), FBox3D::ToMeters(FMath::Max(MaxSpeed, 1.0f)));
    }

    // Only the entities that changed since the last take; the first take lists every one
    if (Changes == IndexNone)
    {
        Changes = World.WatchChanges<FTransformComponent, FBody3DComponent, FCollider3DComponent, FWheel3DComponent,
            FJoint3DComponent, FStaticMeshComponent, FBody3DEvents>();
    }
    ReloadCollisions();
    const TArray<MEntity> Changed = World.TakeChanges(Changes);
    Collisions->Prepare(Changed);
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
    if (!Entity.IsValid() || !Entity.HasComponent<FTransformComponent>()
        || (!Entity.HasComponent<FBody3DComponent>() && !Entity.HasComponent<FCollider3DComponent>()))
    {
        return false;
    }
    const FCollider3DComponent* const Collider = Entity.FindComponent<FCollider3DComponent>();
    const bool bGround = Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField;
    return Entity.GetWorld()->GetType() != EWorldType::Edit || !Entity.HasComponent<FGeneratedComponent>() || bGround;
}

void MPhysics3D::TakeEntity(MEntity Entity, float StepTime)
{
    // An entity that is gone or lacks a body or collider loses its body
    const bool bWanted = WantsBody(Entity);
    const int32* Index = BodyIndices.Find(Entity.GetNumber());
    if (Index != nullptr && (Bodies[*Index].Entity != Entity || !bWanted))
    {
        RemoveBody(*Index);
        ++TakenCount;
        Index = nullptr;
    }
    if (!bWanted)
    {
        return;
    }
    ++TakenCount;
    FBody& Body = MakeOrChangeBody(Entity, Index);

    // A wheel or a joint, or one that went away, follows its entity once every body is taken
    if (Entity.HasComponent<FWheel3DComponent>() || Entity.HasComponent<FJoint3DComponent>() || Body.WheelJointId != 0
        || Body.JointId != 0)
    {
        JointsToTake.Add(Entity);
    }
    TakeEnabled(Body);
    TakeTransform(Body, Entity.GetComponent<FTransformComponent>(), StepTime);
}

MPhysics3D::FBody& MPhysics3D::MakeOrChangeBody(MEntity Entity, const int32* Index)
{
    // A new entity gets a body; a known one changes its body in place
    const FTransform& Placed = Entity.GetComponent<FTransformComponent>().World;
    if (Index == nullptr)
    {
        BodyIndices.Add(Entity.GetNumber(), Bodies.Num());
        FBody Made;
        Made.Entity = Entity;
        Bodies.Add(MoveTemp(Made));
        MakeBody(Bodies.Last(), Placed);
        return Bodies.Last();
    }

    // Box3D sets fast turning only when it makes a body; a height field's body sits at a corner
    FBody& Body = Bodies[*Index];
    const FCollider3DComponent* const Collider = Entity.FindComponent<FCollider3DComponent>();
    const bool bHeightField = (Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField)
        || (Body.Collider.IsSet() && Body.Collider->Shape == ECollider3DShape::HeightField);
    const TOptional<FCollider3DComponent> NewCollider = Collider != nullptr
        ? TOptional<FCollider3DComponent>(GetScaledCollider(*Collider, Placed.Scale))
        : TOptional<FCollider3DComponent>();
    if (Body.bWheel != Entity.HasComponent<FWheel3DComponent>()
        || (bHeightField && !HasSameGeometry(Body.Collider, NewCollider)))
    {
        DestroyBody(Body);
        MakeBody(Body, Placed);
    }
    else
    {
        ChangeBody(Body, Entity.FindComponent<FBody3DComponent>(), NewCollider, Placed.Scale);
    }

    // A body that starts or stops listening hears the touches it is in already
    if (Entity.HasComponent<FBody3DEvents>() != Body.bListens)
    {
        Body.bListens = !Body.bListens;
        RemakeShapes(Body);
    }
    return Body;
}

void MPhysics3D::TakeEnabled(FBody& Body)
{
    // A switched off entity keeps its body, out of the physics world until it is switched on again
    if (Body.Entity.IsActive() == Body.bEnabled)
    {
        return;
    }
    Body.bEnabled = !Body.bEnabled;
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    if (Body.bEnabled)
    {
        b3Body_Enable(Id);
        FBox3D::WakeAround(Id);
    }
    else
    {
        // Box3D wakes what touches the body, but not what a joint holds on it
        FBox3D::WakeAround(Id);
        b3Body_Disable(Id);
        ForgetTouches(Body.Entity);
    }
}

void MPhysics3D::TakeTransform(FBody& Body, const FTransformComponent& Transform, float StepTime)
{
    const FTransform& Placed = Transform.World;
    const bool bTeleported = Transform.Teleports != Body.Teleports;
    Body.Teleports = Transform.Teleports;
    if (Placed.Location == Body.Transform.Location && Placed.Rotation == Body.Transform.Rotation)
    {
        return;
    }

    // A kinematic body sweeps to its new place over the step; any other body is set there
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const b3WorldTransform Where = FBox3D::GetBodyPlacement(Origin, Placed, Body.Collider);
    const b3BodyType Type = b3Body_GetType(Id);
    if (Type == b3_kinematicBody && StepTime > 0.0f && Body.bEnabled && !bTeleported)
    {
        // Box3D skips a move too slow to wake a sleeping body
        b3Body_SetAwake(Id, true);
        b3Body_SetTargetTransform(Id, Where, StepTime, true);
        if (!Body.bTargeted)
        {
            Body.bTargeted = true;
            Targeted.Add(Body.Entity);
        }
    }
    else
    {
        if (Type == b3_staticBody && StepTime > 0.0f && ++Body.StaticMoves == 2)
        {
            FLog::Warning(LogPhysics3D,
                "'{}' has a static body that moves again and again. Give it a Body 3D of type Kinematic, so it carries "
                "and pushes what it meets.",
                Body.Entity.GetName());
        }

        // What sleeps wakes, so it falls from there and its old contacts end. A static body never sleeps: what it leaves
        // and what it meets wakes
        const bool bWakesOthers = Type == b3_staticBody && Body.bEnabled;
        if (bWakesOthers)
        {
            FBox3D::WakeAround(Id);
        }
        b3Body_SetTransform(Id, Where.p, Where.q);
        if (bWakesOthers)
        {
            FBox3D::WakeAround(Id);
        }
        else if (Body.bEnabled)
        {
            b3Body_SetAwake(Id, true);
        }
    }
    Body.Transform = Placed;
}

void MPhysics3D::ChangeBody(FBody& Body, const FBody3DComponent* Settings,
    const TOptional<FCollider3DComponent>& NewCollider, const FVector& Scale)
{
    // Each setting is set only when it changed
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TOptional<FBody3DComponent> NewSettings =
        Settings != nullptr ? TOptional<FBody3DComponent>(*Settings) : TOptional<FBody3DComponent>();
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
    FBox3D::SetChangedSettings(Id, Body.Settings, NewSettings);
    Body.Settings = NewSettings;

    // Shapes are made again for a new shape, scale, mesh or static change
    const bool bMesh = NewCollider.IsSet() && NewCollider->Shape == ECollider3DShape::Mesh;
    const FMeshKey MeshKey = bMesh ? MCollisions::GetMeshKey(Body.Entity, *NewCollider) : FMeshKey();
    const bool bMeshChanged = bMesh
        && (Body.Transform.Scale != Scale || Body.MeshKey != MeshKey
            || (OldType == b3_staticBody) != (Type == b3_staticBody));
    const bool bSameCollider = Body.Collider.IsSet() == NewCollider.IsSet() && (!NewCollider.IsSet() || *Body.Collider == *NewCollider);
    if (bMeshChanged || (!bSameCollider && !HasSameGeometry(Body.Collider, NewCollider)))
    {
        Body.Collider = NewCollider;
        Body.Transform.Scale = Scale;
        Body.MeshKey = MeshKey;
        RemakeShapes(Body);
        return;
    }
    Body.Transform.Scale = Scale;
    if (!bSameCollider)
    {
        ChangeMaterial(Body, *NewCollider);
    }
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

void MPhysics3D::WriteToEntities()
{
    ENGINE_TRACE_SCOPE("Physics3D.Write");
    const TArray<int32> Moved = FindMovedBodies();
    for (const int32 Index : Moved)
    {
        WriteBody(Bodies[Index]);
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

TArray<int32> MPhysics3D::FindMovedBodies()
{
    // Marked first so children are placed relative to their parent in any order
    const b3BodyEvents Moves = b3World_GetBodyEvents(b3LoadWorldId(WorldId));
    TArray<int32> Moved;
    for (int32 Event = 0; Event < Moves.moveCount; ++Event)
    {
        const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(Moves.moveEvents[Event].userData));
        if (Index == nullptr || !Bodies[*Index].Settings.IsSet())
        {
            continue;
        }
        FBody& Body = Bodies[*Index];
        const bool bDriven = Body.Settings->Type == EBody3DType::Kinematic && !Body.bTargeted
            && (Body.Settings->Velocity != FVector() || Body.Settings->AngularVelocity != FVector());
        if (Body.Settings->Type == EBody3DType::Dynamic || bDriven)
        {
            Moved.Add(*Index);
            Body.bMoved = true;
        }
    }
    return Moved;
}

void MPhysics3D::WriteBody(FBody& Body)
{
    // A body at rest changes nothing, so the change lists hear only of the bodies that moved
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    FTransform Local;
    const FTransform Placed = ComputeNewWorld(Body.Entity, &Local);
    Body.Entity.SetIfChanged(&FTransformComponent::Local, Local);
    const FVector Velocity = FBox3D::FromMeters(b3Body_GetLinearVelocity(Id));
    const FVector AngularVelocity = FBox3D::FromRadians(b3Body_GetAngularVelocity(Id));
    if (const FBody3DComponent& Settings = Body.Entity.GetComponent<FBody3DComponent>();
        Settings.Velocity != Velocity || Settings.AngularVelocity != AngularVelocity)
    {
        FBody3DComponent& Changed = Body.Entity.EditComponent<FBody3DComponent>();
        Changed.Velocity = Velocity;
        Changed.AngularVelocity = AngularVelocity;
    }
    Body.Transform = Placed;
    Body.Settings->Velocity = Velocity;
    Body.Settings->AngularVelocity = AngularVelocity;
}

FTransform MPhysics3D::ComputeNewWorld(MEntity Entity, FTransform* OutLocal) const
{
    // A body that the step moved is where the step left it
    const MEntity Parent = Entity.GetParent();
    const bool bParent = Parent.IsValid() && Parent.HasComponent<FTransformComponent>();
    const FTransformComponent& Transform = Entity.GetComponent<FTransformComponent>();
    const FTransform Above = bParent ? ComputeNewWorld(Parent, nullptr) : FTransform();
    const FTransform ParentWorld = bParent && Transform.bMounted ? Transform.Mount * Above : Above;
    const FBody* const Body = FindBody(Entity);
    if (Body == nullptr || !Body->bMoved)
    {
        if (OutLocal != nullptr)
        {
            *OutLocal = Transform.Local;
        }
        return bParent ? Transform.Local * ParentWorld : Transform.World;
    }

    // Made local to the parent, then back, as the world computes it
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

uint64 MPhysics3D::FindBodyId(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? Body->BodyId : 0;
}

bool MPhysics3D::HasArtCollision(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    const MCollisions::FAssetCollision* const Collision = Body != nullptr ? Collisions->Find(Body->MeshKey) : nullptr;
    return Collision != nullptr && !Collision->Pieces.IsEmpty();
}

const FGrayImage* MPhysics3D::FindHeightMap(FAssetId Id) const
{
    return Collisions->FindHeightMap(Id);
}

void MPhysics3D::ReloadCollisions()
{
    // The old collision lives until the bodies that use it have new shapes
    const TArray<TUniquePtr<MCollisions::FAssetCollision>> Old = Collisions->Reload();
    for (FBody& Body : Bodies)
    {
        const bool bReloaded = Old.ContainsByPredicate([&Body](const TUniquePtr<MCollisions::FAssetCollision>& Each)
        {
            return Each->Key == Body.MeshKey;
        });
        if (bReloaded && Body.Collider.IsSet() && Body.Collider->Shape == ECollider3DShape::Mesh)
        {
            RemakeShapes(Body);
        }
    }
}

void MPhysics3D::AddDebugShapes(MWorld& World, const MDebugDraw& Debug, float Alpha, TArray<FDebugShape>& Out) const
{
    FPhysics3DDebug::AddColliderShapes(Debug, World, Alpha, Out);
}

void MPhysics3D::OnOriginShifted(MWorld&, const FVector& Offset)
{
    // The bodies stay where they are; only the measures from the engine's origin change
    Origin += FBox3D::ToWorldMeters(Offset);
    for (FBody& Body : Bodies)
    {
        Body.Transform.Location -= Offset;
    }
    for (FContact3D& Contact : Contacts)
    {
        Contact.Point -= Offset;
    }
    for (FPush& Push : Pushes)
    {
        if (Push.Point.IsSet())
        {
            *Push.Point -= Offset;
        }
    }
}

void MPhysics3D::DrawDebug(MWorld& World)
{
    MDebugDraw* const Debug = World.FindSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }
    for (const FContact3D& Contact : Contacts)
    {
        FPhysics3DDebug::DrawContact(*Debug, Contact);
    }
    if (Debug->IsShown(MDebugCategories::Velocities))
    {
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type != EBody3DType::Static)
            {
                FPhysics3DDebug::DrawVelocity(*Debug, Body.Transform.Location, Body.Settings->Velocity);
            }
        }
    }
}
