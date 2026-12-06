#include "Physics2D/MPhysics2D.h"

#include "Jobs/MJobSystem.h"
#include "Profiling/Library/FTrace.h"

#include "Components/MComponentRegistry.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Scenes/Library/FScene.h"

#include <box2d/box2d.h>

// Between the engine's measures and the physics': centimeters and meters, degrees and
// radians, the world's transforms and the 2D plane
class FBox2D final
{
public: // Functions
    FBox2D() = delete;

    /** A 2D vector in centimeters, in meters */
    [[nodiscard]] static b2Vec2 ToMeters(FVector2 Value) { return {Value.X / MPhysics2D::CentimetersPerMeter, Value.Y / MPhysics2D::CentimetersPerMeter}; }

    /** A 2D vector in meters, in centimeters */
    [[nodiscard]] static FVector2 FromMeters(b2Vec2 Value) { return {Value.x * MPhysics2D::CentimetersPerMeter, Value.y * MPhysics2D::CentimetersPerMeter}; }

    /** Where the world transform Placed puts a body on Plane, in meters */
    [[nodiscard]] static b2Vec2 GetPosition(const FScenePlane& Plane, const FTransform& Placed) { return ToMeters(Plane.ToPlane(Placed.Location)); }

    /** Which way the world transform Placed turns a body on Plane */
    [[nodiscard]] static b2Rot GetRotation(const FScenePlane& Plane, const FTransform& Placed) { return b2MakeRot(Plane.ToPlaneAngle(Placed.Rotation)); }

    /** The physics' kind of body for Settings; static without them */
    [[nodiscard]] static b2BodyType GetType(const TOptional<FBody2DComponent>& Settings)
    {
        if (!Settings.IsSet())
        {
            return b2_staticBody;
        }
        switch (Settings->Type)
        {
            case EBody2DType::Static:
                return b2_staticBody;
            case EBody2DType::Kinematic:
                return b2_kinematicBody;
            case EBody2DType::Dynamic:
                return b2_dynamicBody;
        }
        return b2_staticBody;
    }

    /** The user data that names the entity with the number Number */
    [[nodiscard]] static void* ToUserData(uint32 Number) { return reinterpret_cast<void*>(static_cast<uintptr_t>(Number)); }

    /** The number of the entity that user data UserData names */
    [[nodiscard]] static uint32 FromUserData(void* UserData) { return static_cast<uint32>(reinterpret_cast<uintptr_t>(UserData)); }
};

void MPhysics2D::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FBody2DComponent>();
    Types.Register<FCollider2DComponent>();
    Types.RegisterSceneSettings<FPhysics2DSettings>();
}

void MPhysics2D::RegisterSubsystem(MComponentRegistry& Types, MJobSystem* InJobs, MDebugDraw* InDebug)
{
    if (InDebug != nullptr)
    {
        FPhysics2DDebug::AddCategories(*InDebug);
    }
    Types.RegisterSubsystem<MPhysics2D>({
        .Group = ETickGroup::Physics,
        .UsedWith = {&FReflection::GetStruct<FBody2DComponent>(), &FReflection::GetStruct<FCollider2DComponent>()},
        .Create = [InJobs]()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MPhysics2D>(InJobs));
        },
    });
}

MPhysics2D::MPhysics2D(MJobSystem* InJobs)
    : Jobs(InJobs)
{
    b2WorldDef Definition = b2DefaultWorldDef();
    Definition.gravity = {0.0f, 0.0f};

    // Box2D splits its step into one task per worker; each task runs once, on the job system
    if (Jobs != nullptr && Jobs->GetWorkerCount() > 0)
    {
        Definition.workerCount = Jobs->GetWorkerCount() + 1;
        Definition.userTaskContext = this;
        Definition.enqueueTask = [](b2TaskCallbackFcn* Task, void* TaskContext, void* UserContext) -> void*
        {
            MPhysics2D& Physics = *static_cast<MPhysics2D*>(UserContext);
            TUniquePtr<FJobHandle> Handle = MakeUnique<FJobHandle>(Physics.Jobs->Start(1, 1, [Task, TaskContext](int32, int32, int32)
            {
                Task(TaskContext);
            }));
            Physics.Tasks.Add(MoveTemp(Handle));
            return Physics.Tasks.Last().Get();
        };
        Definition.finishTask = [](void* UserTask, void* UserContext)
        {
            static_cast<MPhysics2D*>(UserContext)->Jobs->Wait(*static_cast<FJobHandle*>(UserTask));
        };
    }
    WorldId = b2StoreWorldId(b2CreateWorld(&Definition));
}

MPhysics2D::~MPhysics2D()
{
    b2DestroyWorld(b2LoadWorldId(WorldId));
}

void MPhysics2D::OnOriginShifted(MWorld& World, const FVector& Offset)
{
    const FScenePlane ScenePlane = FScenePlane::Of(World);
    for (FBody& Body : Bodies)
    {
        Body.Transform.Location -= Offset;
        b2Body_SetTransform(b2LoadBodyId(Body.BodyId), FBox2D::GetPosition(ScenePlane, Body.Transform), FBox2D::GetRotation(ScenePlane, Body.Transform));
    }
}

void MPhysics2D::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World);
    {
        ENGINE_TRACE_SCOPE("Physics2D.Step");
        b2World_Step(b2LoadWorldId(WorldId), FixedDeltaTime, SubStepCount);
        Tasks.Clear();
        ENGINE_TRACE_COUNTER("Physics2D.AwakeBodies", b2World_GetAwakeBodyCount(b2LoadWorldId(WorldId)));
    }
    WriteToEntities();
    ReadEvents(World);
    DrawDebug(World, FixedDeltaTime);
    FireEvents(World);
}

bool MPhysics2D::HasSameSettings(const FBody2DComponent& A, const FBody2DComponent& B)
{
    return A.Type == B.Type && A.LinearDamping == B.LinearDamping && A.AngularDamping == B.AngularDamping && A.GravityScale == B.GravityScale && A.bFixedRotation == B.bFixedRotation && A.bBullet == B.bBullet;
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
    return Entity.IsValid() && Entity.IsActive() && Entity.Has<FTransformComponent>() && (Entity.Has<FBody2DComponent>() || Entity.Has<FCollider2DComponent>());
}

void MPhysics2D::TakeEntity(MEntity Entity)
{
    // An entity that is gone, switched off, or no longer has a body or a collider, loses its body; so does a gone entity whose number a new one took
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
    const FBody2DComponent* const Settings = Entity.Find<FBody2DComponent>();
    const FCollider2DComponent* const Collider = Entity.Find<FCollider2DComponent>();
    const FTransform& Placed = Entity.Get<FTransformComponent>().World;

    // A new entity gets a body; a known one whose settings or collider changed gets it again, where the entity is now
    FBody* Body = Index != nullptr ? &Bodies[*Index] : nullptr;
    const bool bSameSettings = Body != nullptr && Body->Settings.IsSet() == (Settings != nullptr) && (Settings == nullptr || HasSameSettings(*Body->Settings, *Settings));
    const bool bSameCollider = Body != nullptr && Body->Collider.IsSet() == (Collider != nullptr) && (Collider == nullptr || *Body->Collider == *Collider);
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

    // What gameplay changed since the last step: a transform moves the body at once, a velocity steers it
    const b2BodyId Id = b2LoadBodyId(Body->BodyId);
    if (Placed.Location != Body->Transform.Location || Placed.Rotation != Body->Transform.Rotation)
    {
        b2Body_SetTransform(Id, FBox2D::GetPosition(Plane, Placed), FBox2D::GetRotation(Plane, Placed));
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
    const FBody2DComponent* const Settings = Body.Entity.Find<FBody2DComponent>();
    const FCollider2DComponent* const Collider = Body.Entity.Find<FCollider2DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<FBody2DComponent>(*Settings) : TOptional<FBody2DComponent>();
    Body.Collider = Collider != nullptr ? TOptional<FCollider2DComponent>(*Collider) : TOptional<FCollider2DComponent>();
    Body.Transform = WorldTransform;
    Body.Velocity = Settings != nullptr ? Settings->Velocity : FVector2{};
    Body.AngularVelocity = Settings != nullptr ? Settings->AngularVelocity : 0.0f;

    // The body where the entity is, with its settings; a collider alone is a static body
    b2BodyDef Definition = b2DefaultBodyDef();
    Definition.type = FBox2D::GetType(Body.Settings);
    Definition.position = FBox2D::GetPosition(Plane, WorldTransform);
    Definition.rotation = FBox2D::GetRotation(Plane, WorldTransform);
    Definition.userData = FBox2D::ToUserData(Body.Entity.GetNumber());
    if (Settings != nullptr)
    {
        Definition.linearVelocity = FBox2D::ToMeters(Settings->Velocity);
        Definition.angularVelocity = FMath::DegreesToRadians(Settings->AngularVelocity);
        Definition.linearDamping = Settings->LinearDamping;
        Definition.angularDamping = Settings->AngularDamping;
        Definition.gravityScale = Settings->GravityScale;
        Definition.isBullet = Settings->bBullet;
        Definition.motionLocks.angularZ = Settings->bFixedRotation;
    }
    const b2BodyId Id = b2CreateBody(b2LoadWorldId(WorldId), &Definition);
    Body.BodyId = b2StoreBodyId(Id);
    Body.ShapeId = 0;
    if (Collider == nullptr)
    {
        return;
    }

    // Its shape. Every shape reports what it touches, and is noticed by sensors
    b2ShapeDef Shape = b2DefaultShapeDef();
    Shape.density = Collider->Density;
    Shape.material.friction = Collider->Friction;
    Shape.material.restitution = Collider->Restitution;
    Shape.isSensor = Collider->bSensor;
    Shape.enableSensorEvents = true;
    Shape.enableContactEvents = !Collider->bSensor;
    if (Collider->Shape == ECollider2DShape::Circle)
    {
        const b2Circle Circle{.center = FBox2D::ToMeters(Collider->Offset), .radius = Collider->Radius / CentimetersPerMeter};
        Body.ShapeId = b2StoreShapeId(b2CreateCircleShape(Id, &Shape, &Circle));
    }
    else
    {
        const FVector2 HalfSize = Collider->Size * (0.5f / CentimetersPerMeter);
        const b2Polygon Box = b2MakeOffsetBox(HalfSize.X, HalfSize.Y, FBox2D::ToMeters(Collider->Offset), b2Rot_identity);
        Body.ShapeId = b2StoreShapeId(b2CreatePolygonShape(Id, &Shape, &Box));
    }
}

void MPhysics2D::DestroyBody(const FBody& Body)
{
    if (b2Body_IsValid(b2LoadBodyId(Body.BodyId)))
    {
        b2DestroyBody(b2LoadBodyId(Body.BodyId));
    }
    for (int32 Index = Touching.Num() - 1; Index >= 0; --Index)
    {
        if (Touching[Index].A == Body.Entity || Touching[Index].B == Body.Entity)
        {
            Touching.RemoveAt(Index);
        }
    }
}

void MPhysics2D::WriteToEntities()
{
    ENGINE_TRACE_SCOPE("Physics2D.Write");

    // Static bodies stay where gameplay puts them; the others write where the step took them
    for (FBody& Body : Bodies)
    {
        if (!Body.Settings.IsSet() || Body.Settings->Type == EBody2DType::Static)
        {
            continue;
        }
        const b2BodyId Id = b2LoadBodyId(Body.BodyId);
        // The body's place in the world, made local to the parent when there is one
        FTransform Local;
        FTransform Placed = Body.Entity.ComputeWorldTransform();
        Placed.Location = Plane.FromPlane(FBox2D::FromMeters(b2Body_GetPosition(Id)), Plane.GetDepth(Placed.Location));
        Placed.Rotation = Plane.FromPlaneAngle(b2Rot_GetAngle(b2Body_GetRotation(Id)));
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
        const FVector2 Velocity = FBox2D::FromMeters(b2Body_GetLinearVelocity(Id));
        const float AngularVelocity = FMath::RadiansToDegrees(b2Body_GetAngularVelocity(Id));
        if (const FBody2DComponent& Settings = Body.Entity.Get<FBody2DComponent>(); Settings.Velocity != Velocity || Settings.AngularVelocity != AngularVelocity)
        {
            FBody2DComponent& Changed = Body.Entity.Edit<FBody2DComponent>();
            Changed.Velocity = Velocity;
            Changed.AngularVelocity = AngularVelocity;
        }
        Body.Transform = Placed;
        Body.Velocity = Velocity;
        Body.AngularVelocity = AngularVelocity;
    }
}

MEntity MPhysics2D::FindShapeEntity(MWorld& World, uint64 ShapeId) const
{
    const b2ShapeId Shape = b2LoadShapeId(ShapeId);
    if (!b2Shape_IsValid(Shape))
    {
        return MEntity();
    }
    return World.GetEntity(FBox2D::FromUserData(b2Body_GetUserData(b2Shape_GetBody(Shape))));
}

void MPhysics2D::SetTouching(MEntity A, MEntity B, bool bTouching)
{
    for (int32 Index = 0; Index < Touching.Num(); ++Index)
    {
        const FContact2D& Pair = Touching[Index];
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
        Touching.Add({.A = A, .B = B, .Point = FVector2{}, .Normal = FVector2{}});
    }
}

void MPhysics2D::ReadEvents(MWorld& World)
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Ended.SetNum(0);
    const b2WorldId Id = b2LoadWorldId(WorldId);
    const b2ContactEvents Touches = b2World_GetContactEvents(Id);
    for (int32 Index = 0; Index < Touches.beginCount; ++Index)
    {
        const b2ContactBeginTouchEvent& Event = Touches.beginEvents[Index];
        const MEntity A = FindShapeEntity(World, b2StoreShapeId(Event.shapeIdA));
        const MEntity B = FindShapeEntity(World, b2StoreShapeId(Event.shapeIdB));
        if (!A.IsValid() || !B.IsValid())
        {
            continue;
        }

        // Where they touch: the first point of the contact, or between the two bodies when it has none
        const b2BodyId BodyA = b2Shape_GetBody(Event.shapeIdA);
        const b2BodyId BodyB = b2Shape_GetBody(Event.shapeIdB);
        const b2Vec2 CenterA = b2Body_GetPosition(BodyA);
        const b2Vec2 CenterB = b2Body_GetPosition(BodyB);
        b2Vec2 Point{(CenterA.x + CenterB.x) * 0.5f, (CenterA.y + CenterB.y) * 0.5f};
        b2Vec2 Normal = b2Normalize(b2Sub(CenterB, CenterA));
        if (b2Contact_IsValid(Event.contactId))
        {
            const b2ContactData Data = b2Contact_GetData(Event.contactId);
            if (Data.manifold.pointCount > 0)
            {
                Point = b2OffsetPos(b2Body_GetWorldCenter(BodyA), Data.manifold.points[0].anchorA);
                Normal = Data.manifold.normal;
            }
        }
        Contacts.Add({.A = A, .B = B, .Point = FBox2D::FromMeters(Point), .Normal = FVector2{Normal.x, Normal.y}});
        SetTouching(A, B, true);
    }
    for (int32 Index = 0; Index < Touches.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(World, b2StoreShapeId(Touches.endEvents[Index].shapeIdA)), FindShapeEntity(World, b2StoreShapeId(Touches.endEvents[Index].shapeIdB)), false);
    }
    const b2SensorEvents Sensors = b2World_GetSensorEvents(Id);
    for (int32 Index = 0; Index < Sensors.beginCount; ++Index)
    {
        const MEntity Sensor = FindShapeEntity(World, b2StoreShapeId(Sensors.beginEvents[Index].sensorShapeId));
        const MEntity Visitor = FindShapeEntity(World, b2StoreShapeId(Sensors.beginEvents[Index].visitorShapeId));
        if (Sensor.IsValid() && Visitor.IsValid())
        {
            const b2Vec2 SensorCenter = b2Body_GetPosition(b2Shape_GetBody(Sensors.beginEvents[Index].sensorShapeId));
            const b2Vec2 VisitorCenter = b2Body_GetPosition(b2Shape_GetBody(Sensors.beginEvents[Index].visitorShapeId));
            const b2Vec2 Normal = b2Normalize(b2Sub(VisitorCenter, SensorCenter));
            Contacts.Add({.A = Sensor, .B = Visitor, .Point = FBox2D::FromMeters(VisitorCenter), .Normal = FVector2{Normal.x, Normal.y}});
            SetTouching(Sensor, Visitor, true);
        }
    }
    for (int32 Index = 0; Index < Sensors.endCount; ++Index)
    {
        SetTouching(FindShapeEntity(World, b2StoreShapeId(Sensors.endEvents[Index].sensorShapeId)), FindShapeEntity(World, b2StoreShapeId(Sensors.endEvents[Index].visitorShapeId)), false);
    }
}

void MPhysics2D::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them; an entity a call destroyed hears nothing more
    const TArray<FContact2D> Began(Contacts);
    for (const FContact2D& Contact : Began)
    {
        if (const FBody2DEvents* const Events = Contact.A.Find<FBody2DEvents>(); Events != nullptr && Contact.B.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch2D{.Other = Contact.B, .Point = Contact.Point, .Normal = Contact.Normal});
        }
        if (const FBody2DEvents* const Events = Contact.B.Find<FBody2DEvents>(); Events != nullptr && Contact.A.IsValid())
        {
            Events->OnTouchBegin.Broadcast(World, FTouch2D{.Other = Contact.A, .Point = Contact.Point, .Normal = -Contact.Normal});
        }
    }
    const TArray<FContact2D> Stopped(Ended);
    for (const FContact2D& Pair : Stopped)
    {
        if (const FBody2DEvents* const Events = Pair.A.Find<FBody2DEvents>(); Events != nullptr && Pair.B.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.B);
        }
        if (const FBody2DEvents* const Events = Pair.B.Find<FBody2DEvents>(); Events != nullptr && Pair.A.IsValid())
        {
            Events->OnTouchEnd.Broadcast(World, Pair.A);
        }
    }
}

bool MPhysics2D::IsTouching(MEntity A, MEntity B) const
{
    for (const FContact2D& Pair : Touching)
    {
        if ((Pair.A == A && Pair.B == B) || (Pair.A == B && Pair.B == A))
        {
            return true;
        }
    }
    return false;
}

TArray<MEntity> MPhysics2D::GetTouching(MEntity Entity) const
{
    TArray<MEntity> Found;
    for (const FContact2D& Pair : Touching)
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

void MPhysics2D::DrawDebug(MWorld& World, float FixedDeltaTime)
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
    for (const FContact2D& Contact : Contacts)
    {
        RecentContacts.Add({.Contact = Contact, .TimeLeft = ContactDrawTime});
    }
    MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }

    // A dot where they touched, with a line along the direction from A to B
    for (const FRecentContact& Recent : RecentContacts)
    {
        const FVector Point = Plane.FromPlane(Recent.Contact.Point);
        Debug->Circle(FPhysics2DDebug::Contacts, Point, 6.0f);
        Debug->Line(FPhysics2DDebug::Contacts, Point, Plane.FromPlane(Recent.Contact.Point + Recent.Contact.Normal * 30.0f));
    }

    // Each moving body's velocity, as the way it goes in a quarter of a second
    if (Debug->IsShown(FPhysics2DDebug::Velocities))
    {
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type != EBody2DType::Static)
            {
                const FVector2 Position = Plane.ToPlane(Body.Transform.Location);
                Debug->Line(FPhysics2DDebug::Velocities, Body.Transform.Location, Plane.FromPlane(Position + Body.Velocity * 0.25f, Plane.GetDepth(Body.Transform.Location)));
            }
        }
    }
}
