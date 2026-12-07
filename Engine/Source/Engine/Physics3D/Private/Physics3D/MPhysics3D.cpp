#include "Physics3D/MPhysics3D.h"

#include "Jobs/MJobSystem.h"
#include "Profiling/Library/FTrace.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugDraw.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Physics3D/Library/FBox3D.h"
#include "Scenes/Library/FScene.h"

#include <box3d/box3d.h>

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
    : Jobs(InJobs), Loader(InLoader)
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
    FBody& Body = MakeOrChangeBody(Entity, Index);

    // A wheel or a joint, or one that went away, follows its entity once every body is taken
    if (Entity.Has<FWheel3DComponent>() || Entity.Has<FJoint3DComponent>() || Body.WheelJointId != 0 || Body.JointId != 0)
    {
        JointsToTake.Add(Entity);
    }
    TakeEnabled(Body);
    TakeTransform(Body, Entity.Get<FTransformComponent>(), StepTime);
}

MPhysics3D::FBody& MPhysics3D::MakeOrChangeBody(MEntity Entity, const int32* Index)
{
    // A new entity gets a body; a known one changes its body in place, so it keeps sleeping, touching and its id
    const FTransform& Placed = Entity.Get<FTransformComponent>().World;
    if (Index == nullptr)
    {
        BodyIndices.Add(Entity.GetNumber(), Bodies.Num());
        FBody Made;
        Made.Entity = Entity;
        Bodies.Add(MoveTemp(Made));
        MakeBody(Bodies.Last(), Placed);
        return Bodies.Last();
    }

    // Box3D sets fast turning, which wheels need, only when it makes a body; a height field's body sits at a corner of the field
    FBody& Body = Bodies[*Index];
    const FCollider3DComponent* const Collider = Entity.Find<FCollider3DComponent>();
    const bool bHeightField = (Collider != nullptr && Collider->Shape == ECollider3DShape::HeightField) || (Body.Collider.IsSet() && Body.Collider->Shape == ECollider3DShape::HeightField);
    const TOptional<FCollider3DComponent> NewCollider = Collider != nullptr ? TOptional<FCollider3DComponent>(FBox3D::GetScaledCollider(*Collider, Placed.Scale)) : TOptional<FCollider3DComponent>();
    if (Body.bWheel != Entity.Has<FWheel3DComponent>() || (bHeightField && !HasSameGeometry(Body.Collider, NewCollider)))
    {
        DestroyBody(Body);
        MakeBody(Body, Placed);
    }
    else
    {
        ChangeBody(Body, Entity.Find<FBody3DComponent>(), NewCollider, Placed.Scale);
    }

    // A body that starts or stops listening reports touches from new shapes, so it hears those it is in already
    if (Entity.Has<FBody3DEvents>() != Body.bListens)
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
    if (Body.bEnabled)
    {
        b3Body_Enable(b3LoadBodyId(Body.BodyId));
    }
    else
    {
        b3Body_Disable(b3LoadBodyId(Body.BodyId));
        ForgetTouches(Body.Entity);
    }
}

void MPhysics3D::TakeTransform(FBody& Body, const FTransformComponent& Transform, float StepTime)
{
    const FTransform& Placed = Transform.World;
    if (Placed.Location == Body.Transform.Location && Placed.Rotation == Body.Transform.Rotation)
    {
        return;
    }

    // A kinematic body sweeps to its new place over the step, carrying and pushing what it meets; a teleport, or any other body, is set there
    const b3BodyId Id = b3LoadBodyId(Body.BodyId);
    const b3WorldTransform Where = FBox3D::GetBodyPlacement(Origin, Placed, Body.Collider);
    const b3BodyType Type = b3Body_GetType(Id);
    if (Type == b3_kinematicBody && StepTime > 0.0f && Body.bEnabled && !Transform.bLastMoveTeleported)
    {
        // Box3D skips a move too slow to wake a sleeping body, so the body is woken first and no move is lost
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
            FLog::Warning(LogPhysics3D, "'{}' has a static body that moves again and again. Give it a Body 3D of type Kinematic, so it carries and pushes what it meets.", Body.Entity.GetName());
        }
        b3Body_SetTransform(Id, Where.p, Where.q);

        // A sleeping body set somewhere else wakes, so it falls from there and its old contacts end
        if (Type != b3_staticBody && Body.bEnabled)
        {
            b3Body_SetAwake(Id, true);
        }
    }
    Body.Transform = Placed;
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
    FBox3D::SetChangedSettings(Id, Body.Settings, NewSettings);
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
    if (NewCollider.IsSet() && *NewCollider != *Body.Collider)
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
    // Marked first, so a child's place is made relative to where its parent is now in any order; a kinematic
    // body moves only by its own velocities, and one sent to a place is already there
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
        const bool bDriven = Body.Settings->Type == EBody3DType::Kinematic && !Body.bTargeted && (Body.Settings->Velocity != FVector{} || Body.Settings->AngularVelocity != FVector{});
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
