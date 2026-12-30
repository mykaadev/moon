#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"

#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Libraries/LPhysics3DDebugLibrary.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystemCollisions.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

#include <box3d/box3d.h>

void SPhysics3DSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Physics;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CBody3DComponent>(), &LReflectionLibrary::GetStruct<CCollider3DComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SPhysics3DSubsystem>(MoveTemp(Type));
}

SPhysics3DSubsystem::SPhysics3DSubsystem()
{
    LayerNames.Add("Default");
}

void SPhysics3DSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    Collisions = MakeUnique<MCollisions>(Jobs, Session.FindSubsystem<MAssetLoader>());
    MakePhysicsWorld();
}

void SPhysics3DSubsystem::MakePhysicsWorld()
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
            SPhysics3DSubsystem& Physics = *static_cast<SPhysics3DSubsystem*>(UserContext);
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
            static_cast<SPhysics3DSubsystem*>(UserContext)->Jobs->WaitOwn(*static_cast<FJobHandle*>(UserTask));
        };
    }
    else
    {
        Definition.workerCount = 1;
    }
    WorldId = b3StoreWorldId(b3CreateWorld(&Definition));
}

SPhysics3DSubsystem::~SPhysics3DSubsystem()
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

void SPhysics3DSubsystem::StepPhysicsWorld(float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("Physics3D.Step");
    const b3WorldId World = b3LoadWorldId(WorldId);
    bSplitsStep = b3World_GetAwakeBodyCount(World) + b3World_GetCounters(World).awakeContactCount >= WorkToSplit;
    const uint64 Start = LTraceLibrary::Now();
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
    LTraceLibrary::AddParts(Start, Parts);
    ENGINE_TRACE_COUNTER("Physics3D.Shapes", b3World_GetCounters(World).shapeCount);
    ENGINE_TRACE_COUNTER("Physics3D.AwakeBodies", b3World_GetAwakeBodyCount(World));
    ENGINE_TRACE_COUNTER("Physics3D.AwakeContacts", b3World_GetCounters(World).awakeContactCount);
}

void SPhysics3DSubsystem::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World, FixedDeltaTime);
    ApplyPushes();
    if (bHeightFieldsDestroyed)
    {
        bHeightFieldsDestroyed = false;
        Collisions->ReleaseHeightMaps(Bodies);
    }
    StepPhysicsWorld(FixedDeltaTime);
    World.ChangeQuietly(Changes, [this]
    {
        WriteToEntities();
    });
    ReadEvents();
    DrawDebug(World);
    FireEvents(World);
}

void SPhysics3DSubsystem::OnEditUpdate(MWorld& World, float)
{
    TakeFromEntities(World, 0.0f);
    if (bHeightFieldsDestroyed)
    {
        bHeightFieldsDestroyed = false;
        Collisions->ReleaseHeightMaps(Bodies);
    }
}

void SPhysics3DSubsystem::Prepare(TArrayView<const FEntity> Entities)
{
    Collisions->Prepare(Entities);
}

void SPhysics3DSubsystem::TakeFromEntities(MWorld& World, float StepTime)
{
    ENGINE_TRACE_SCOPE("Physics3D.Take");

    // The scene's gravity and speed limit
    const FPhysics3DSettings Settings = LSceneLibrary::GetSettings<FPhysics3DSettings>(World);
    if (const FVector WantedGravity = LSceneLibrary::GetGravity(World); WantedGravity != Gravity)
    {
        Gravity = WantedGravity;
        b3World_SetGravity(b3LoadWorldId(WorldId), LBox3DLibrary::ToMeters(Gravity));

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
        b3World_SetMaximumLinearSpeed(b3LoadWorldId(WorldId), LBox3DLibrary::ToMeters(LMathLibrary::Max(MaxSpeed, 1.0f)));
    }

    // Only the entities that changed since the last take; the first take lists every one
    if (Changes == IndexNone)
    {
        Moves = World.WatchChanges<CTransformComponent>();
        Changes = World.WatchChanges<CBody3DComponent, CCollider3DComponent, CWheel3DComponent,
            CJoint3DComponent, CStaticMeshComponent, FBody3DEvents>();

        // Every body has a transform, so the first list has them all, in the order they were made. The simulation keeps that order
        (void)World.TakeChanges(Changes);
    }
    AddMoved(World);
    ReloadCollisions();
    const TArray<FEntity> Changed = World.TakeChanges(Changes);
    Collisions->Prepare(Changed);
    TakenCount = 0;
    for (const FEntity Entity : Changed)
    {
        TakeEntity(Entity, StepTime);
    }
    ENGINE_TRACE_COUNTER("Physics3D.Taken", TakenCount);
    TakeJoints();
}

void SPhysics3DSubsystem::AddMoved(MWorld& World)
{
    for (const FEntity Entity : World.TakeChanges(Moves))
    {
        const int32* const Index = BodyIndices.Find(Entity.GetNumber());
        if (Index == nullptr)
        {
            if (WantsBody(Entity))
            {
                World.AddChange(Changes, Entity);
            }
            continue;
        }

        // A wheel or a joint is looked at while it moves, as the body it holds on to can be another one
        const FBody& Body = Bodies[*Index];
        const CTransformComponent* const Placed = Entity.FindComponent<CTransformComponent>();
        if (Placed == nullptr || Placed->World != Body.Transform || Placed->Teleports != Body.Teleports
            || Body.bWheel || Body.WheelJointId != 0 || Body.JointId != 0 || Entity.HasComponent<CJoint3DComponent>())
        {
            World.AddChange(Changes, Entity);
        }
    }
}

bool SPhysics3DSubsystem::WantsBody(FEntity Entity)
{
    if (!Entity.IsValid() || !Entity.HasComponent<CTransformComponent>()
        || (!Entity.HasComponent<CBody3DComponent>() && !Entity.HasComponent<CCollider3DComponent>()))
    {
        return false;
    }
    const CCollider3DComponent* const Collider = Entity.FindComponent<CCollider3DComponent>();
    const bool bGround = Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField;
    return Entity.GetWorld()->GetType() != EWorldType::Edit || !Entity.HasComponent<CGeneratedComponent>() || bGround;
}

void SPhysics3DSubsystem::TakeEntity(FEntity Entity, float StepTime)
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
    if (Entity.HasComponent<CWheel3DComponent>() || Entity.HasComponent<CJoint3DComponent>() || Body.WheelJointId != 0
        || Body.JointId != 0)
    {
        JointsToTake.Add(Entity);
    }
    TakeEnabled(Body);
    TakeTransform(Body, Entity.GetComponent<CTransformComponent>(), StepTime);
}

SPhysics3DSubsystem::FBody& SPhysics3DSubsystem::MakeOrChangeBody(FEntity Entity, const int32* Index)
{
    // A new entity gets a body; a known one changes its body in place
    const FTransform& Placed = Entity.GetComponent<CTransformComponent>().World;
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
    const CCollider3DComponent* const Collider = Entity.FindComponent<CCollider3DComponent>();
    const bool bHeightField = (Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField)
        || (Body.Collider.IsSet() && Body.Collider->Shape == ECollider3DShape::HeightField);
    const TOptional<CCollider3DComponent> NewCollider = Collider != nullptr
        ? TOptional<CCollider3DComponent>(GetScaledCollider(*Collider, Placed.Scale))
        : TOptional<CCollider3DComponent>();
    if (Body.bWheel != Entity.HasComponent<CWheel3DComponent>()
        || (bHeightField && !HasSameGeometry(Body.Collider, NewCollider)))
    {
        DestroyBody(Body);
        MakeBody(Body, Placed);
    }
    else
    {
        ChangeBody(Body, Entity.FindComponent<CBody3DComponent>(), NewCollider, Placed.Scale);
    }

    // A body that starts or stops listening hears the touches it is in already
    if (Entity.HasComponent<FBody3DEvents>() != Body.bListens)
    {
        Body.bListens = !Body.bListens;
        RemakeShapes(Body);
    }
    return Body;
}

void SPhysics3DSubsystem::TakeEnabled(FBody& Body)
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
        LBox3DLibrary::WakeAround(Id);
    }
    else
    {
        // Box3D wakes what touches the body, but not what a joint holds on it
        LBox3DLibrary::WakeAround(Id);
        b3Body_Disable(Id);
        ForgetTouches(Body.Entity);
    }
}

void SPhysics3DSubsystem::TakeTransform(FBody& Body, const CTransformComponent& Transform, float StepTime)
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
    const b3WorldTransform Where = LBox3DLibrary::GetBodyPlacement(Origin, Placed, Body.Collider);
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
        if (Type == b3_staticBody && StepTime > 0.0f && !bTeleported && ++Body.StaticMoves == 2)
        {
            LLogLibrary::Warning(LogPhysics3D,
                "'{}' has a static body that moves again and again. Give it a Body 3D of type Kinematic, so it carries "
                "and pushes what it meets.",
                Body.Entity.GetName());
        }

        // What sleeps wakes, so it falls from there and its old contacts end. A static body never sleeps: what it leaves
        // and what it meets wakes
        const bool bWakesOthers = Type == b3_staticBody && Body.bEnabled;
        if (bWakesOthers)
        {
            LBox3DLibrary::WakeAround(Id);
        }
        b3Body_SetTransform(Id, Where.p, Where.q);
        if (bWakesOthers)
        {
            LBox3DLibrary::WakeAround(Id);
        }
        else if (Body.bEnabled)
        {
            b3Body_SetAwake(Id, true);
        }
    }
    Body.Transform = Placed;
}

void SPhysics3DSubsystem::ChangeBody(FBody& Body, const CBody3DComponent* Settings,
    const TOptional<CCollider3DComponent>& NewCollider, const FVector& Scale)
{
    // Each setting is set only when it changed
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const TOptional<CBody3DComponent> NewSettings =
        Settings != nullptr ? TOptional<CBody3DComponent>(*Settings) : TOptional<CBody3DComponent>();
    const b3BodyType Type = LBox3DLibrary::GetType(NewSettings, NewCollider);
    const b3BodyType OldType = b3Body_GetType(Id);
    if (Type != OldType)
    {
        if (Type == b3_dynamicBody)
        {
            LimitInertia(Body);
        }
        b3Body_SetType(Id, Type);
    }
    LBox3DLibrary::SetChangedSettings(Id, Body.Settings, NewSettings);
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

bool SPhysics3DSubsystem::HasSameGeometry(const TOptional<CCollider3DComponent>& A, const TOptional<CCollider3DComponent>& B)
{
    if (!A.IsSet() || !B.IsSet())
    {
        return A.IsSet() == B.IsSet();
    }
    CCollider3DComponent Material = *B;
    Material.Layer = A->Layer;
    Material.Density = A->Density;
    Material.Friction = A->Friction;
    Material.Restitution = A->Restitution;
    return *A == Material;
}

void SPhysics3DSubsystem::WriteToEntities()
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
    for (const FEntity Entity : Targeted)
    {
        if (FBody* const Body = FindBody(Entity))
        {
            b3Body_SetLinearVelocity(b3LoadBodyId(Body->BodyId), LBox3DLibrary::ToMeters(Body->Settings->Velocity));
            b3Body_SetAngularVelocity(b3LoadBodyId(Body->BodyId), LBox3DLibrary::ToRadians(Body->Settings->AngularVelocity));
            Body->bTargeted = false;
        }
    }
    Targeted.SetNum(0);
}

TArray<int32> SPhysics3DSubsystem::FindMovedBodies()
{
    // Marked first so children are placed relative to their parent in any order
    const b3BodyEvents Reported = b3World_GetBodyEvents(b3LoadWorldId(WorldId));
    TArray<int32> Moved;
    for (int32 Event = 0; Event < Reported.moveCount; ++Event)
    {
        const int32* const Index = BodyIndices.Find(LBox3DLibrary::FromUserData(Reported.moveEvents[Event].userData));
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

void SPhysics3DSubsystem::WriteBody(FBody& Body)
{
    // A body at rest changes nothing, so the change lists hear only of the bodies that moved
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    FTransform Local;
    const FTransform Placed = ComputeNewWorld(Body.Entity, &Local);
    Body.Entity.SetIfChanged(&CTransformComponent::Local, Local);
    const FVector Velocity = LBox3DLibrary::FromMeters(b3Body_GetLinearVelocity(Id));
    const FVector AngularVelocity = LBox3DLibrary::FromRadians(b3Body_GetAngularVelocity(Id));
    if (const CBody3DComponent& Settings = Body.Entity.GetComponent<CBody3DComponent>();
        Settings.Velocity != Velocity || Settings.AngularVelocity != AngularVelocity)
    {
        CBody3DComponent& Changed = Body.Entity.EditComponent<CBody3DComponent>();
        Changed.Velocity = Velocity;
        Changed.AngularVelocity = AngularVelocity;
    }
    Body.Transform = Placed;
    Body.Settings->Velocity = Velocity;
    Body.Settings->AngularVelocity = AngularVelocity;
}

FTransform SPhysics3DSubsystem::ComputeNewWorld(FEntity Entity, FTransform* OutLocal) const
{
    // A body that the step moved is where the step left it
    const FEntity Parent = Entity.GetParent();
    const bool bParent = Parent.IsValid() && Parent.HasComponent<CTransformComponent>();
    const CTransformComponent& Transform = Entity.GetComponent<CTransformComponent>();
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
    Placed.Location = LBox3DLibrary::FromPosition(Origin, Where.p);
    Placed.Rotation = LBox3DLibrary::FromQuat(Where.q);
    const FTransform Local = bParent ? Placed.GetRelativeTo(ParentWorld) : Placed;
    if (OutLocal != nullptr)
    {
        *OutLocal = Local;
    }
    return bParent ? Local * ParentWorld : Placed;
}

const SPhysics3DSubsystem::FBody* SPhysics3DSubsystem::FindBody(FEntity Entity) const
{
    if (!Entity.IsValid())
    {
        return nullptr;
    }
    const int32* const Index = BodyIndices.Find(Entity.GetNumber());
    return Index != nullptr && Bodies[*Index].Entity == Entity ? &Bodies[*Index] : nullptr;
}

SPhysics3DSubsystem::FBody* SPhysics3DSubsystem::FindBody(FEntity Entity)
{
    return const_cast<FBody*>(static_cast<const SPhysics3DSubsystem*>(this)->FindBody(Entity));
}

uint64 SPhysics3DSubsystem::FindBodyId(FEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? Body->BodyId : 0;
}

bool SPhysics3DSubsystem::HasArtCollision(FEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    const MCollisions::FAssetCollision* const Collision = Body != nullptr ? Collisions->Find(Body->MeshKey) : nullptr;
    return Collision != nullptr && !Collision->Pieces.IsEmpty();
}

const FGrayImage* SPhysics3DSubsystem::FindHeightMap(FAssetId Id) const
{
    return Collisions->FindHeightMap(Id);
}

void SPhysics3DSubsystem::ReloadCollisions()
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

void SPhysics3DSubsystem::AddDebugShapes(MWorld& World, const SDebugDrawSubsystem& Debug, float Alpha, TArray<FDebugShape>& Out) const
{
    LPhysics3DDebugLibrary::AddColliderShapes(Debug, World, Alpha, Out);
}

void SPhysics3DSubsystem::OnOriginShifted(MWorld&, const FVector& Offset)
{
    // The bodies stay where they are; only the measures from the engine's origin change
    Origin += LBox3DLibrary::ToWorldMeters(Offset);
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

void SPhysics3DSubsystem::DrawDebug(MWorld& World)
{
    SDebugDrawSubsystem* const Debug = World.FindSubsystem<SDebugDrawSubsystem>();
    if (Debug == nullptr)
    {
        return;
    }
    for (const FContact3D& Contact : Contacts)
    {
        LPhysics3DDebugLibrary::DrawContact(World, Contact);
    }
    if (Debug->IsShown(MDebugCategoryRegistry::Velocities))
    {
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type != EBody3DType::Static)
            {
                LPhysics3DDebugLibrary::DrawVelocity(World, Body.Transform.Location, Body.Settings->Velocity);
            }
        }
    }
}
