#include "Physics2D/MPhysics2D.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Debug/Data/FDebugBodies.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "Jobs/MJobSystem.h"
#include "Physics2D/Library/FBox2D.h"
#include "Physics2D/Library/FPhysics2DDebug.h"
#include "Profiling/Library/FTrace.h"
#include "Scenes/Library/FScene.h"

void MPhysics2D::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Physics;
    Type.UsedWith = {&FReflection::GetStruct<FBody2DComponent>(), &FReflection::GetStruct<FCollider2DComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MPhysics2D>(MoveTemp(Type));
}

void MPhysics2D::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    MakePhysicsWorld();
}

void MPhysics2D::MakePhysicsWorld()
{
    b2WorldDef Definition = b2DefaultWorldDef();
    Definition.gravity = b2Vec2(0.0f, 0.0f);

    // Box2D splits its step into one task per worker. Each runs once: on the job system, or at once when the step is small
    if (Jobs != nullptr && Jobs->GetWorkerCount() > 0)
    {
        Definition.workerCount = Jobs->GetWorkerCount() + 1;
        Definition.userTaskContext = this;
        Definition.enqueueTask = [](b2TaskCallbackFcn* Task, void* TaskContext, void* UserContext) -> void*
        {
            MPhysics2D& Physics = *static_cast<MPhysics2D*>(UserContext);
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
            static_cast<MPhysics2D*>(UserContext)->Jobs->WaitOwn(*static_cast<FJobHandle*>(UserTask));
        };
    }
    WorldId = b2StoreWorldId(b2CreateWorld(&Definition));
}

MPhysics2D::~MPhysics2D()
{
    b2DestroyWorld(b2LoadWorldId(WorldId));
}

void MPhysics2D::AddDebugShapes(MWorld& World, const MDebugDraw& Debug, float Alpha, TArray<FDebugShape>& Out) const
{
    FPhysics2DDebug::AddColliderShapes(Debug, World, Alpha, Out);
}

void MPhysics2D::OnOriginShifted(MWorld& World, const FVector& Offset)
{
    const FScenePlane ScenePlane = FScenePlane::Of(World);
    for (FBody& Body : Bodies)
    {
        Body.Transform.Location -= Offset;
        b2Body_SetTransform(b2LoadBodyId(Body.BodyId), FBox2D::GetPosition(ScenePlane, Body.Transform),
            FBox2D::GetRotation(ScenePlane, Body.Transform));
    }
}

void MPhysics2D::StepPhysicsWorld(float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("Physics2D.Step");
    const b2WorldId World = b2LoadWorldId(WorldId);
    bSplitsStep = b2World_GetAwakeBodyCount(World) + b2World_GetCounters(World).awakeContactCount >= WorkToSplit;
    const uint64 Start = FTrace::Now();
    b2World_Step(World, FixedDeltaTime, SubStepCount);
    Tasks.Clear();

    // Box2D times its parts itself
    const b2Profile Profile = b2World_GetProfile(World);
    const FTracePart Parts[] = {
        FTracePart("Physics2D.Pairs", Profile.pairs),
        FTracePart("Physics2D.Collide", Profile.collide),
        FTracePart("Physics2D.Solve", Profile.solve),
        FTracePart("Physics2D.Constraints", Profile.solverSetup + Profile.constraints, 1),
        FTracePart("Physics2D.Move", Profile.transforms, 1),
        FTracePart("Physics2D.Sensors", Profile.sensors),
    };
    FTrace::AddParts(Start, Parts);
    ENGINE_TRACE_COUNTER("Physics2D.AwakeBodies", b2World_GetAwakeBodyCount(World));
    ENGINE_TRACE_COUNTER("Physics2D.AwakeContacts", b2World_GetCounters(World).awakeContactCount);
}

void MPhysics2D::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World);
    StepPhysicsWorld(FixedDeltaTime);
    WriteToEntities();
    ReadEvents(World);
    DrawDebug(World);
    FireEvents(World);
}

bool MPhysics2D::HasSameSettings(const FBody2DComponent& A, const FBody2DComponent& B)
{
    FBody2DComponent Moving = B;
    Moving.Velocity = A.Velocity;
    Moving.AngularVelocity = A.AngularVelocity;
    return A == Moving;
}

void MPhysics2D::TakeFromEntities(MWorld& World)
{
    ENGINE_TRACE_SCOPE("Physics2D.Take");

    // Only the entities that changed since the last take; the first take lists every one
    if (Changes == IndexNone)
    {
        Changes = World.WatchChanges<FTransformComponent, FBody2DComponent, FCollider2DComponent>();
    }
    TArray<MEntity> Changed = World.TakeChanges(Changes);

    // The scene's plane: when it changes, every body is made again on the new one
    if (const FScenePlane WantedPlane = FScenePlane::Of(World); WantedPlane != Plane)
    {
        for (FBody& Body : Bodies)
        {
            DestroyBody(Body);
            Changed.Add(Body.Entity);
        }
        Bodies.Clear();
        BodyIndices.Clear();
        Plane = WantedPlane;
    }

    // The scene's gravity
    const FVector2 WantedGravity = FScene::GetSettings<FPhysics2DSettings>(World).Gravity;
    if (WantedGravity != Gravity)
    {
        Gravity = WantedGravity;
        b2World_SetGravity(b2LoadWorldId(WorldId), FBox2D::ToMeters(Gravity));

        // Box2D wakes nothing for a new gravity, so what it pulls would hang where it sleeps
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type == EBody2DType::Dynamic && Body.Settings->GravityScale != 0.0f)
            {
                b2Body_SetAwake(b2LoadBodyId(Body.BodyId), true);
            }
        }
    }

    TakenCount = 0;
    for (const MEntity Entity : Changed)
    {
        TakeEntity(Entity);
    }
    ENGINE_TRACE_COUNTER("Physics2D.Taken", TakenCount);
}

bool MPhysics2D::WantsBody(MEntity Entity)
{
    return Entity.IsValid() && Entity.IsActive() && Entity.HasComponent<FTransformComponent>()
        && (Entity.HasComponent<FBody2DComponent>() || Entity.HasComponent<FCollider2DComponent>());
}

void MPhysics2D::TakeEntity(MEntity Entity)
{
    // An entity that is gone, switched off, or lacks a body or collider loses its body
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
    const FBody2DComponent* const Settings = Entity.FindComponent<FBody2DComponent>();
    const FCollider2DComponent* const Collider = Entity.FindComponent<FCollider2DComponent>();
    const FTransform& Placed = Entity.GetComponent<FTransformComponent>().World;

    // A new entity gets a body; a changed one gets it again
    FBody* Body = Index != nullptr ? &Bodies[*Index] : nullptr;
    const bool bSameSettings = Body != nullptr && Body->Settings.IsSet() == (Settings != nullptr)
        && (Settings == nullptr || HasSameSettings(*Body->Settings, *Settings));
    const bool bSameCollider = Body != nullptr && Body->Collider.IsSet() == (Collider != nullptr)
        && (Collider == nullptr || *Body->Collider == *Collider);
    if (Body != nullptr && (!bSameSettings || !bSameCollider))
    {
        DestroyBody(*Body);
        MakeBody(*Body, Placed);
    }
    if (Body == nullptr)
    {
        BodyIndices.Add(Entity.GetNumber(), Bodies.Num());
        FBody Made;
        Made.Entity = Entity;
        Bodies.Add(MoveTemp(Made));
        Body = &Bodies.Last();
        MakeBody(*Body, Placed);
    }

    // What gameplay changed since the last step
    const b2BodyId Id = b2LoadBodyId(Body->BodyId);
    if (Placed.Location != Body->Transform.Location || Placed.Rotation != Body->Transform.Rotation)
    {
        b2Body_SetTransform(Id, FBox2D::GetPosition(Plane, Placed), FBox2D::GetRotation(Plane, Placed));

        // What sleeps wakes, so it falls from there and its old contacts end. A static body never sleeps: what it held up
        // wakes, and what it meets, as Box2D looks for no touch between a static body and one that sleeps
        if (b2Body_GetType(Id) == b2_staticBody)
        {
            b2Body_WakeTouching(Id);
            if (Collider != nullptr && !Collider->bSensor)
            {
                FBox2D::WakeAround(Id);
            }
        }
        else
        {
            b2Body_SetAwake(Id, true);
        }
        Body->Transform = Placed;
    }
    if (Settings != nullptr && Settings->Velocity != Body->Velocity)
    {
        b2Body_SetLinearVelocity(Id, FBox2D::ToMeters(Settings->Velocity));
        Body->Velocity = Settings->Velocity;
    }
    if (Settings != nullptr && Settings->AngularVelocity != Body->AngularVelocity)
    {
        b2Body_SetAngularVelocity(Id, FMath::DegreesToRadians(Settings->AngularVelocity));
        Body->AngularVelocity = Settings->AngularVelocity;
    }
    Body->bMoved = true;
}

void MPhysics2D::RemoveBody(int32 Index)
{
    DestroyBody(Bodies[Index]);
    BodyIndices.Remove(Bodies[Index].Entity.GetNumber());
    Bodies.RemoveAtSwap(Index);
    if (Index < Bodies.Num())
    {
        BodyIndices.Add(Bodies[Index].Entity.GetNumber(), Index);
    }
}

void MPhysics2D::MakeBody(FBody& Body, const FTransform& WorldTransform)
{
    const FBody2DComponent* const Settings = Body.Entity.FindComponent<FBody2DComponent>();
    const FCollider2DComponent* const Collider = Body.Entity.FindComponent<FCollider2DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<FBody2DComponent>(*Settings) : TOptional<FBody2DComponent>();
    Body.Collider =
        Collider != nullptr ? TOptional<FCollider2DComponent>(*Collider) : TOptional<FCollider2DComponent>();
    Body.Transform = WorldTransform;
    Body.Velocity = Settings != nullptr ? Settings->Velocity : FVector2();
    Body.AngularVelocity = Settings != nullptr ? Settings->AngularVelocity : 0.0f;

    // The body where the entity is, with its settings and its shape
    const b2BodyDef Definition = FBox2D::MakeBodyDef(Plane, WorldTransform, Body.Settings, Body.Entity.GetNumber());
    const b2BodyId Id = b2CreateBody(b2LoadWorldId(WorldId), &Definition);
    Body.BodyId = b2StoreBodyId(Id);
    if (Collider != nullptr)
    {
        FBox2D::AddShape(Id, *Collider);
    }
}

void MPhysics2D::DestroyBody(const FBody& Body)
{
    if (b2Body_IsValid(b2LoadBodyId(Body.BodyId)))
    {
        b2DestroyBody(b2LoadBodyId(Body.BodyId));
    }
    ForgetTouches(Body.Entity);
}

void MPhysics2D::ForgetTouches(MEntity Entity)
{
    // Box2D reports the old shape's ends without its body
    for (FTouch& Touch : Touching)
    {
        if (Touch.A == Entity || Touch.B == Entity)
        {
            Touch.ShapePairs = 0;
        }
    }
}

void MPhysics2D::WriteToEntities()
{
    ENGINE_TRACE_SCOPE("Physics2D.Write");

    // Box2D tells which bodies are awake: the others are where they were
    const b2BodyEvents Moves = b2World_GetBodyEvents(b2LoadWorldId(WorldId));
    for (int32 Event = 0; Event < Moves.moveCount; ++Event)
    {
        if (const int32* const Index = BodyIndices.Find(FBox2D::FromUserData(Moves.moveEvents[Event].userData)))
        {
            Bodies[*Index].bMoved = true;
        }
    }

    // Static bodies stay where gameplay puts them; the others write where the step took them, a child also when its parent moved
    for (FBody& Body : Bodies)
    {
        const bool bMoved = Body.bMoved || Body.Entity.GetParent().IsValid();
        Body.bMoved = false;
        if (!bMoved || !Body.Settings.IsSet() || Body.Settings->Type == EBody2DType::Static)
        {
            continue;
        }
        // The body's place in the world, made local to the parent when there is one
        const b2BodyId Id = b2LoadBodyId(Body.BodyId);
        FTransform Placed = Body.Entity.ComputeWorldTransform();
        Placed.Location = Plane.FromPlane(FBox2D::FromMeters(b2Body_GetPosition(Id)), Plane.GetDepth(Placed.Location));
        Placed.Rotation = Plane.FromPlaneAngle(b2Rot_GetAngle(b2Body_GetRotation(Id)));
        const MEntity Parent = Body.Entity.GetParent();
        const bool bHasParent = Parent.IsValid() && Parent.HasComponent<FTransformComponent>();
        const FTransform Local = bHasParent ? Placed.GetRelativeTo(Parent.ComputeWorldTransform()) : Placed;

        // A body at rest changes nothing, so the change lists hear only of the bodies that moved
        Body.Entity.SetIfChanged(&FTransformComponent::Local, Local);
        if (bHasParent)
        {
            Placed = Body.Entity.ComputeWorldTransform();
        }
        const FVector2 Velocity = FBox2D::FromMeters(b2Body_GetLinearVelocity(Id));
        const float AngularVelocity = FMath::RadiansToDegrees(b2Body_GetAngularVelocity(Id));
        if (const FBody2DComponent& Settings = Body.Entity.GetComponent<FBody2DComponent>();
            Settings.Velocity != Velocity || Settings.AngularVelocity != AngularVelocity)
        {
            FBody2DComponent& Changed = Body.Entity.EditComponent<FBody2DComponent>();
            Changed.Velocity = Velocity;
            Changed.AngularVelocity = AngularVelocity;
        }
        Body.Transform = Placed;
        Body.Velocity = Velocity;
        Body.AngularVelocity = AngularVelocity;
    }
}

bool MPhysics2D::SetTouching(MEntity A, MEntity B, bool bTouching)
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
            Ended.Add(Touch);
            Touching.RemoveAt(Index);
            return true;
        }
    }
    if (!bTouching)
    {
        return false;
    }
    FTouch Began;
    Began.A = A;
    Began.B = B;
    Began.ShapePairs = 1;
    Touching.Add(Began);
    return true;
}

void MPhysics2D::EndForgottenTouches()
{
    // Its entity was destroyed or switched off, or its shape was made again apart
    int32 Index = 0;
    while (Index < Touching.Num())
    {
        if (Touching[Index].ShapePairs > 0)
        {
            ++Index;
            continue;
        }
        Ended.Add(Touching[Index]);
        Touching.RemoveAt(Index);
    }
}

void MPhysics2D::ReadEvents(MWorld& World)
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Ended.SetNum(0);
    const b2WorldId Id = b2LoadWorldId(WorldId);
    const b2ContactEvents Touches = b2World_GetContactEvents(Id);
    for (const b2ContactBeginTouchEvent& Event :
        TArrayView<const b2ContactBeginTouchEvent>(Touches.beginEvents, Touches.beginCount))
    {
        const MEntity A = FBox2D::FindEntity(World, Event.shapeIdA);
        const MEntity B = FBox2D::FindEntity(World, Event.shapeIdB);
        if (SetTouching(A, B, true))
        {
            Contacts.Add(FBox2D::MakeContact(A, B, Event));
        }
    }
    for (const b2ContactEndTouchEvent& Event :
        TArrayView<const b2ContactEndTouchEvent>(Touches.endEvents, Touches.endCount))
    {
        SetTouching(FBox2D::FindEntity(World, Event.shapeIdA), FBox2D::FindEntity(World, Event.shapeIdB), false);
    }
    const b2SensorEvents Sensors = b2World_GetSensorEvents(Id);
    for (const b2SensorBeginTouchEvent& Event :
        TArrayView<const b2SensorBeginTouchEvent>(Sensors.beginEvents, Sensors.beginCount))
    {
        const MEntity Sensor = FBox2D::FindEntity(World, Event.sensorShapeId);
        const MEntity Visitor = FBox2D::FindEntity(World, Event.visitorShapeId);
        if (SetTouching(Sensor, Visitor, true))
        {
            Contacts.Add(FBox2D::MakeSensorContact(Sensor, Visitor, Event));
        }
    }
    for (const b2SensorEndTouchEvent& Event :
        TArrayView<const b2SensorEndTouchEvent>(Sensors.endEvents, Sensors.endCount))
    {
        SetTouching(
            FBox2D::FindEntity(World, Event.sensorShapeId), FBox2D::FindEntity(World, Event.visitorShapeId), false);
    }
    EndForgottenTouches();
}

void MPhysics2D::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them
    const TArray<FContact2D> Began(Contacts);
    for (const FContact2D& Contact : Began)
    {
        FireTouchBegin(World, Contact.A, FTouch2D(Contact.B, Contact.Point, Contact.Normal));
        FireTouchBegin(World, Contact.B, FTouch2D(Contact.A, Contact.Point, -Contact.Normal));
    }
    const TArray<FTouch> Stopped(Ended);
    for (const FTouch& Pair : Stopped)
    {
        FireTouchEnd(World, Pair.A, Pair.B);
        FireTouchEnd(World, Pair.B, Pair.A);
    }
}

void MPhysics2D::FireTouchBegin(MWorld& World, MEntity Entity, const FTouch2D& Touch)
{
    if (const FBody2DEvents* const Events = Entity.FindComponent<FBody2DEvents>(); Events != nullptr && Touch.Other.IsValid())
    {
        Events->OnTouchBegin.Broadcast(World, Touch);
    }
}

void MPhysics2D::FireTouchEnd(MWorld& World, MEntity Entity, MEntity Other)
{
    if (const FBody2DEvents* const Events = Entity.FindComponent<FBody2DEvents>(); Events != nullptr && Other.IsValid())
    {
        Events->OnTouchEnd.Broadcast(World, Other);
    }
}

bool MPhysics2D::IsTouching(MEntity A, MEntity B) const
{
    return Touching.ContainsByPredicate([A, B](const FTouch& Touch)
    {
        return Touch.IsPair(A, B);
    });
}

TArray<MEntity> MPhysics2D::GetTouching(MEntity Entity) const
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

void MPhysics2D::AddDebugBodies(FDebugBodies& Out) const
{
    for (const FBody& Body : Bodies)
    {
        const b2BodyId Id = b2LoadBodyId(Body.BodyId);
        FDebugBody Found;
        Found.Entity = Body.Entity;
        Found.bAwake = b2Body_GetType(Id) != b2_staticBody && b2Body_IsAwake(Id);
        Out.Bodies.Add(Found);
    }
    for (const FTouch& Touch : Touching)
    {
        // The sensor comes first, then what is in it
        const FCollider2DComponent* const Second = Touch.B.FindComponent<FCollider2DComponent>();
        const bool bSwap = Second != nullptr && Second->bSensor;
        const MEntity First = bSwap ? Touch.B : Touch.A;
        const FCollider2DComponent* const Collider = First.FindComponent<FCollider2DComponent>();
        Out.Contacts.Add(FDebugContact(First, bSwap ? Touch.A : Touch.B, Collider != nullptr && Collider->bSensor));
    }
}

void MPhysics2D::DrawDebug(MWorld& World)
{
    MDebugDraw* const Debug = World.FindSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }
    for (const FContact2D& Contact : Contacts)
    {
        FPhysics2DDebug::DrawContact(*Debug, Plane, Contact);
    }
    if (Debug->IsShown(MDebugCategories::Velocities))
    {
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type != EBody2DType::Static)
            {
                FPhysics2DDebug::DrawVelocity(*Debug, Plane, Body.Transform.Location, Body.Velocity);
            }
        }
    }
}
