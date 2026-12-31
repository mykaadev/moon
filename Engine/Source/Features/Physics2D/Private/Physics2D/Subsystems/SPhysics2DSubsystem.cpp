#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"

#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Math/Libraries/LPolygonsLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Components/CJoint2DComponent.h"
#include "Physics2D/Libraries/LBox2DLibrary.h"
#include "Physics2D/Libraries/LPhysics2DDebugLibrary.h"
#include "Physics2D/Objects/MCapsuleSpace2D.h"
#include "Physics2D/Objects/MJoints2D.h"
#include "Physics2D/Types/FBody2DEvents.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Debug/Types/FDebugBodies.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Solids/Objects/MCharacterMover.h"

/** How many shapes of a loose body count for the box around it. More are rare, and lie in the same place */
static constexpr int32 MaxLooseShapes = 32;

void SPhysics2DSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Physics;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CBody2DComponent>(), &LReflectionLibrary::GetStruct<CCollider2DComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SPhysics2DSubsystem>(MoveTemp(Type));
}

SPhysics2DSubsystem::SPhysics2DSubsystem()
    : Joints(MakeUnique<MJoints2D>())
{
}

void SPhysics2DSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
    MakePhysicsWorld();
}

void SPhysics2DSubsystem::MakePhysicsWorld()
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
            SPhysics2DSubsystem& Physics = *static_cast<SPhysics2DSubsystem*>(UserContext);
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
            static_cast<SPhysics2DSubsystem*>(UserContext)->Jobs->WaitOwn(*static_cast<FJobHandle*>(UserTask));
        };
    }
    const b2WorldId World = b2CreateWorld(&Definition);
    LBox2DLibrary::AllowOneWay(World);
    WorldId = b2StoreWorldId(World);
}

SPhysics2DSubsystem::~SPhysics2DSubsystem()
{
    b2DestroyWorld(b2LoadWorldId(WorldId));
}

void SPhysics2DSubsystem::AddDebugShapes(MWorld& World, const SDebugDrawSubsystem& Debug, float Alpha, TArray<FDebugShape>& Out) const
{
    LPhysics2DDebugLibrary::AddColliderShapes(Debug, World, Alpha, Out);
    LPhysics2DDebugLibrary::AddOutlineShapes(Debug, World, Alpha, Out);
    LPhysics2DDebugLibrary::AddJointShapes(Debug, World, Alpha, Out);
}

void SPhysics2DSubsystem::OnOriginShifted(MWorld& World, const FVector& Offset)
{
    const FScenePlane ScenePlane = FScenePlane::Of(World);
    for (FBody& Body : Bodies)
    {
        Body.Transform.Location -= Offset;
        b2Body_SetTransform(b2LoadBodyId(Body.BodyId), LBox2DLibrary::GetPosition(ScenePlane, Body.Transform),
            LBox2DLibrary::GetRotation(ScenePlane, Body.Transform));
    }
    Joints->Shift(LBox2DLibrary::ToMeters(ScenePlane.ToPlane(Offset)));
}

void SPhysics2DSubsystem::StepPhysicsWorld(float FixedDeltaTime)
{
    ENGINE_TRACE_SCOPE("Physics2D.Step");
    const b2WorldId World = b2LoadWorldId(WorldId);
    bSplitsStep = b2World_GetAwakeBodyCount(World) + b2World_GetCounters(World).awakeContactCount >= WorkToSplit;
    const uint64 Start = LTraceLibrary::Now();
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
    LTraceLibrary::AddParts(Start, Parts);
    ENGINE_TRACE_COUNTER("Physics2D.AwakeBodies", b2World_GetAwakeBodyCount(World));
    ENGINE_TRACE_COUNTER("Physics2D.AwakeContacts", b2World_GetCounters(World).awakeContactCount);
}

void SPhysics2DSubsystem::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    TakeFromEntities(World);
    StepPhysicsWorld(FixedDeltaTime);
    World.ChangeQuietly(Changes, [this]
    {
        WriteToEntities();
    });
    ReadEvents(World);
    DrawDebug(World);
    FireEvents(World);
}

bool SPhysics2DSubsystem::HasSameSettings(const CBody2DComponent& A, const CBody2DComponent& B)
{
    CBody2DComponent Moving = B;
    Moving.Velocity = A.Velocity;
    Moving.AngularVelocity = A.AngularVelocity;
    return A == Moving;
}

void SPhysics2DSubsystem::TakeFromEntities(MWorld& World)
{
    ENGINE_TRACE_SCOPE("Physics2D.Take");

    // Only the entities that changed since the last take; the first take lists every one
    if (Changes == IndexNone)
    {
        Moves = World.WatchChanges<CTransformComponent>();
        Changes = World.WatchChanges<CBody2DComponent, CCollider2DComponent, COutlines2DComponent, CJoint2DComponent>();

        // Every body has a transform, so the first list has them all, in the order they were made. The simulation keeps that order
        (void)World.TakeChanges(Changes);
    }
    bool bFollowJoints = AddMoved(World);
    TArray<FEntity> Changed = World.TakeChanges(Changes);

    // The scene's plane: when it changes, every body is made again on the new one
    if (const FScenePlane WantedPlane = FScenePlane::Of(World); WantedPlane != Plane)
    {
        Joints->Clear();
        for (FBody& Body : Bodies)
        {
            DestroyBody(Body);
            Changed.Add(Body.Entity);
        }
        Bodies.Clear();
        BodyIndices.Clear();
        Plane = WantedPlane;
    }

    // The scene's gravity along its plane
    const FVector2 WantedGravity = Plane.ToPlane(LSceneLibrary::GetGravity(World));
    if (WantedGravity != Gravity)
    {
        Gravity = WantedGravity;
        b2World_SetGravity(b2LoadWorldId(WorldId), LBox2DLibrary::ToMeters(Gravity));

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
    for (const FEntity Entity : Changed)
    {
        TakeEntity(Entity);
    }
    ENGINE_TRACE_COUNTER("Physics2D.Taken", TakenCount);

    // Once every body is there
    bFollowJoints |= TakenCount > 0;
    if (bFollowJoints && !Joints->IsEmpty())
    {
        Joints->Follow(World, b2LoadWorldId(WorldId), [this](FEntity Entity)
        {
            const int32* const Index = BodyIndices.Find(Entity.GetNumber());
            return Index != nullptr ? b2LoadBodyId(Bodies[*Index].BodyId) : b2_nullBodyId;
        });
    }
}

bool SPhysics2DSubsystem::AddMoved(MWorld& World)
{
    bool bJoined = false;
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
        const FBody& Body = Bodies[*Index];
        const CTransformComponent* const Placed = Entity.FindComponent<CTransformComponent>();
        if (Placed == nullptr || Placed->World != Body.Transform)
        {
            World.AddChange(Changes, Entity);
        }

        // It can have another parent now, which its joint holds on to
        bJoined = bJoined || (!Joints->IsEmpty() && Entity.HasComponent<CJoint2DComponent>());
    }
    return bJoined;
}

bool SPhysics2DSubsystem::WantsBody(FEntity Entity)
{
    return Entity.IsValid() && Entity.IsActive() && Entity.HasComponent<CTransformComponent>()
        && (Entity.HasComponent<CBody2DComponent>() || Entity.HasComponent<CCollider2DComponent>() || Entity.HasComponent<COutlines2DComponent>());
}

void SPhysics2DSubsystem::TakeEntity(FEntity Entity)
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
    if (Entity.HasComponent<CJoint2DComponent>())
    {
        Joints->Add(Entity);
    }
    const CBody2DComponent* const Settings = Entity.FindComponent<CBody2DComponent>();
    const CCollider2DComponent* const Collider = Entity.FindComponent<CCollider2DComponent>();
    const FTransform& Placed = Entity.GetComponent<CTransformComponent>().World;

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
    TakeOutlines(*Body);

    // What gameplay changed since the last step
    const b2BodyId Id = b2LoadBodyId(Body->BodyId);
    if (Placed.Location != Body->Transform.Location || Placed.Rotation != Body->Transform.Rotation)
    {
        b2Body_SetTransform(Id, LBox2DLibrary::GetPosition(Plane, Placed), LBox2DLibrary::GetRotation(Plane, Placed));

        // What sleeps wakes, so it falls from there and its old contacts end. A static body never sleeps: what it held up
        // wakes, and what it meets, as Box2D looks for no touch between a static body and one that sleeps
        if (b2Body_GetType(Id) == b2_staticBody)
        {
            b2Body_WakeTouching(Id);
            if (Collider != nullptr ? !Collider->bSensor : !Body->Pieces.IsEmpty())
            {
                LBox2DLibrary::WakeAround(Id);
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
        b2Body_SetLinearVelocity(Id, LBox2DLibrary::ToMeters(Settings->Velocity));
        Body->Velocity = Settings->Velocity;
    }
    if (Settings != nullptr && Settings->AngularVelocity != Body->AngularVelocity)
    {
        b2Body_SetAngularVelocity(Id, LMathLibrary::DegreesToRadians(Settings->AngularVelocity));
        Body->AngularVelocity = Settings->AngularVelocity;
    }
    Body->bMoved = true;
}

void SPhysics2DSubsystem::RemoveBody(int32 Index)
{
    DestroyBody(Bodies[Index]);
    BodyIndices.Remove(Bodies[Index].Entity.GetNumber());
    Bodies.RemoveAtSwap(Index);
    if (Index < Bodies.Num())
    {
        BodyIndices.Add(Bodies[Index].Entity.GetNumber(), Index);
    }
}

void SPhysics2DSubsystem::MakeBody(FBody& Body, const FTransform& WorldTransform)
{
    const CBody2DComponent* const Settings = Body.Entity.FindComponent<CBody2DComponent>();
    const CCollider2DComponent* const Collider = Body.Entity.FindComponent<CCollider2DComponent>();
    Body.Settings = Settings != nullptr ? TOptional<CBody2DComponent>(*Settings) : TOptional<CBody2DComponent>();
    Body.Collider =
        Collider != nullptr ? TOptional<CCollider2DComponent>(*Collider) : TOptional<CCollider2DComponent>();
    Body.Transform = WorldTransform;
    Body.Velocity = Settings != nullptr ? Settings->Velocity : FVector2();
    Body.AngularVelocity = Settings != nullptr ? Settings->AngularVelocity : 0.0f;

    // The body where the entity is, with its settings and its shape
    const b2BodyDef Definition = LBox2DLibrary::MakeBodyDef(Plane, WorldTransform, Body.Settings, Body.Entity.GetNumber());
    const b2BodyId Id = b2CreateBody(b2LoadWorldId(WorldId), &Definition);
    Body.BodyId = b2StoreBodyId(Id);
    Body.Pieces.Clear();
    if (Collider != nullptr)
    {
        LBox2DLibrary::AddShape(Id, *Collider);
    }
}

void SPhysics2DSubsystem::TakeOutlines(FBody& Body)
{
    const COutlines2DComponent* const Outlines = Body.Entity.FindComponent<COutlines2DComponent>();
    if (Outlines == nullptr && Body.Pieces.IsEmpty())
    {
        return;
    }
    const b2BodyId Id = b2LoadBodyId(Body.BodyId);
    const int32 Count = Outlines != nullptr ? Outlines->Pieces.Num() : 0;
    const bool bSameFeel = Outlines != nullptr && Outlines->Friction == Body.OutlineFriction && Outlines->Restitution == Body.OutlineRestitution;
    for (int32 Index = 0; Index < Body.Pieces.Num(); ++Index)
    {
        if (!bSameFeel || Index >= Count || Outlines->Pieces[Index] != Body.Pieces[Index].Piece)
        {
            RemovePiece(Body, Body.Pieces[Index]);
        }
    }
    Body.Pieces.SetNum(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FOutlinePiece& Piece = Body.Pieces[Index];
        if (Piece.Piece != Outlines->Pieces[Index])
        {
            Piece.Piece = Outlines->Pieces[Index];
            LBox2DLibrary::AddOutline(Id, *Outlines, *Piece.Piece, Piece.Shapes);
        }
    }
    if (Outlines != nullptr)
    {
        Body.OutlineFriction = Outlines->Friction;
        Body.OutlineRestitution = Outlines->Restitution;
    }
}

void SPhysics2DSubsystem::RemovePiece(const FBody& Body, FOutlinePiece& Piece)
{
    if (!Piece.Piece.IsValid())
    {
        return;
    }
    const b2BodyId Id = b2LoadBodyId(Body.BodyId);
    LBox2DLibrary::WakeAround(Id, *Piece.Piece);
    TArray<b2ContactData> Touching;
    Touching.SetNum(b2Body_GetContactCapacity(Id));
    for (const uint64 Stored : Piece.Shapes)
    {
        // Box2D tells of its ends without the entity, so they are counted here
        const b2ShapeId Shape = b2LoadShapeId(Stored);
        const int32 Count = Touching.IsEmpty() ? 0 : b2Shape_GetContactData(Shape, Touching.GetData(), Touching.Num());
        for (const b2ContactData& Contact : TArrayView<const b2ContactData>(Touching.GetData(), Count))
        {
            Touches.Lose(FindShapeEntity(b2StoreShapeId(Contact.shapeIdA)), FindShapeEntity(b2StoreShapeId(Contact.shapeIdB)));
        }
        b2DestroyShape(Shape, false);
    }
    Piece = FOutlinePiece();
}

void SPhysics2DSubsystem::DestroyBody(const FBody& Body)
{
    if (b2Body_IsValid(b2LoadBodyId(Body.BodyId)))
    {
        b2DestroyBody(b2LoadBodyId(Body.BodyId));
    }
    ForgetTouches(Body.Entity);
}

void SPhysics2DSubsystem::ForgetTouches(FEntity Entity)
{
    // Box2D reports the old shape's ends without its body
    Touches.Forget(Entity);
}

void SPhysics2DSubsystem::WriteToEntities()
{
    ENGINE_TRACE_SCOPE("Physics2D.Write");

    // Box2D tells which bodies are awake: the others are where they were
    const b2BodyEvents Reported = b2World_GetBodyEvents(b2LoadWorldId(WorldId));
    for (int32 Event = 0; Event < Reported.moveCount; ++Event)
    {
        if (const int32* const Index = BodyIndices.Find(LBox2DLibrary::FromUserData(Reported.moveEvents[Event].userData)))
        {
            Bodies[*Index].bMoved = true;
        }
    }

    // A child also writes when its parent moved
    for (FBody& Body : Bodies)
    {
        Body.bMoved = Body.bMoved || Body.Entity.GetParent().IsValid();
    }
    for (FBody& Body : Bodies)
    {
        WriteBody(Body);
    }
}

void SPhysics2DSubsystem::WriteBody(FBody& Body)
{
    if (!Body.bMoved)
    {
        return;
    }
    Body.bMoved = false;

    // The body above it first, whatever their order, as its own place is told from there
    for (FEntity Above = Body.Entity.GetParent(); Above.IsValid(); Above = Above.GetParent())
    {
        if (const int32* const Index = BodyIndices.Find(Above.GetNumber()))
        {
            WriteBody(Bodies[*Index]);
            break;
        }
    }

    // Static bodies stay where gameplay puts them; the others write where the step took them
    if (!Body.Settings.IsSet() || Body.Settings->Type == EBody2DType::Static)
    {
        return;
    }

    // The body's place in the world, made local to the parent when there is one
    const b2BodyId Id = b2LoadBodyId(Body.BodyId);
    FTransform Placed = Body.Entity.ComputeWorldTransform();
    Placed.Location = Plane.FromPlane(LBox2DLibrary::FromMeters(b2Body_GetPosition(Id)), Plane.GetDepth(Placed.Location));
    Placed.Rotation = Plane.FromPlaneAngle(b2Rot_GetAngle(b2Body_GetRotation(Id)));
    const bool bHasParent = Body.Entity.HasSpace();
    const FTransform Local = bHasParent ? Placed.GetRelativeTo(Body.Entity.ComputeSpace()) : Placed;

    // A body at rest changes nothing, so the change lists hear only of the bodies that moved
    Body.Entity.SetIfChanged(&CTransformComponent::Local, Local);
    if (bHasParent)
    {
        Placed = Body.Entity.ComputeWorldTransform();
    }
    const FVector2 Velocity = LBox2DLibrary::FromMeters(b2Body_GetLinearVelocity(Id));
    const float AngularVelocity = LMathLibrary::RadiansToDegrees(b2Body_GetAngularVelocity(Id));
    if (const CBody2DComponent& Settings = Body.Entity.GetComponent<CBody2DComponent>();
        Settings.Velocity != Velocity || Settings.AngularVelocity != AngularVelocity)
    {
        CBody2DComponent& Changed = Body.Entity.EditComponent<CBody2DComponent>();
        Changed.Velocity = Velocity;
        Changed.AngularVelocity = AngularVelocity;
    }
    Body.Transform = Placed;
    Body.Velocity = Velocity;
    Body.AngularVelocity = AngularVelocity;
}

TOptional<FHit2D> SPhysics2DSubsystem::CastRay(FVector2 From, FVector2 To) const
{
    b2RayResult Closest = b2RayResult();
    const FVector2 Path = To - From;
    b2World_CastRay(b2LoadWorldId(WorldId), LBox2DLibrary::ToMeters(From), LBox2DLibrary::ToMeters(Path), b2DefaultQueryFilter(),
        [](b2ShapeId Shape, b2Pos Point, b2Vec2 Normal, float Fraction, void* Context)
        {
            if (Fraction <= 0.0f || b2Shape_IsSensor(Shape) || LBox2DLibrary::IsInnerSide(Shape, Point, Normal))
            {
                return -1.0f;
            }

            // Shapes come in any order: the closest stays, and the ray ends there
            b2RayResult& Result = *static_cast<b2RayResult*>(Context);
            Result.shapeId = Shape;
            Result.point = Point;
            Result.normal = Normal;
            Result.fraction = Fraction;
            Result.hit = true;
            return Fraction;
        }, &Closest);
    FHit2D Hit;
    Hit.Entity = Closest.hit ? FindShapeEntity(b2StoreShapeId(Closest.shapeId)) : FEntity();
    if (!Hit.Entity.IsValid())
    {
        return {};
    }
    Hit.Point = LBox2DLibrary::FromMeters(Closest.point);
    Hit.Normal = LBox2DLibrary::FromDirection(Closest.normal);
    Hit.Distance = Path.Length() * Closest.fraction;
    return Hit;
}

FEntity SPhysics2DSubsystem::FindShapeEntity(uint64 ShapeId) const
{
    const b2ShapeId Shape = b2LoadShapeId(ShapeId);
    const int32* const Index = b2Shape_IsValid(Shape) ? BodyIndices.Find(LBox2DLibrary::FromUserData(b2Body_GetUserData(b2Shape_GetBody(Shape)))) : nullptr;
    return Index != nullptr ? Bodies[*Index].Entity : FEntity();
}

TOptional<FSolidHit> SPhysics2DSubsystem::FindSolid(const FVector& From, const FVector& To) const
{
    // In a 3D scene, what is on the plane is no wall for what is not
    const TOptional<FHit2D> Hit = Plane.bFlat && Plane.ToPlane(From) != Plane.ToPlane(To) ? CastRay(Plane.ToPlane(From), Plane.ToPlane(To)) : TOptional<FHit2D>();
    if (!Hit.IsSet())
    {
        return {};
    }
    return FSolidHit(Hit->Entity, Plane.FromPlane(Hit->Point, Plane.GetDepth(From)), Plane.FromPlane(Hit->Normal), Hit->Distance);
}

TOptional<FVector> SPhysics2DSubsystem::FindLastStill(const FVector& From, const FVector& To) const
{
    // A way straight at the plane meets nothing: what is on it has no end above and below
    const FVector2 Start = Plane.ToPlane(From);
    if (!Plane.bFlat || Plane.ToPlane(To) == Start)
    {
        return {};
    }
    float Last = -1.0f;
    b2World_CastRay(b2LoadWorldId(WorldId), LBox2DLibrary::ToMeters(Start), LBox2DLibrary::ToMeters(Plane.ToPlane(To) - Start), b2DefaultQueryFilter(),
        [](b2ShapeId Shape, b2Pos Point, b2Vec2 Normal, float Fraction, void* Context)
        {
            // Goes on through all of them
            if (!b2Shape_IsSensor(Shape) && b2Body_GetType(b2Shape_GetBody(Shape)) != b2_dynamicBody && !LBox2DLibrary::IsInnerSide(Shape, Point, Normal))
            {
                float& Farthest = *static_cast<float*>(Context);
                Farthest = LMathLibrary::Max(Farthest, Fraction);
            }
            return 1.0f;
        }, &Last);
    return Last >= 0.0f ? TOptional<FVector>(From + (To - From) * Last) : TOptional<FVector>();
}

uint64 SPhysics2DSubsystem::GetStillNumber(const FVector& Min, const FVector& Max) const
{
    uint64 Number = 0;
    OverlapShapes(Min, Max, [](b2ShapeId Shape, void* Context)
    {
        const b2BodyId Body = b2Shape_GetBody(Shape);
        if (!b2Shape_IsSensor(Shape) && b2Body_GetType(Body) != b2_dynamicBody)
        {
            // They come in any order, so their hashes are added up
            const FVector2 Middle = LBox2DLibrary::FromMeters(b2Body_GetPosition(Body));
            const float Place[] = {Middle.X, Middle.Y, b2Rot_GetAngle(b2Body_GetRotation(Body))};
            *static_cast<uint64*>(Context) += LHashLibrary::Floats(b2StoreShapeId(Shape), Place);
        }
        return true;
    }, &Number);
    return Number;
}

bool SPhysics2DSubsystem::MayHaveSolid(const FVector& Min, const FVector& Max) const
{
    // The first one that is no sensor says enough
    bool bNone = true;
    OverlapShapes(Min, Max, [](b2ShapeId Shape, void* Context)
    {
        bool& bClear = *static_cast<bool*>(Context);
        bClear = b2Shape_IsSensor(Shape);
        return bClear;
    }, &bNone);
    return !bNone;
}

void SPhysics2DSubsystem::AddBodies(MWorld& World, const FVector& Min, const FVector& Max, TArray<FSolidBody>& Out) const
{
    // Read from the colliders, since a scene that is edited has no bodies. In a 3D scene, what is on the plane is solid only for what is too
    static constexpr float HalfDepth = 100000.0f;
    static constexpr float HalfWall = 2.0f;
    const FScenePlane ScenePlane = FScenePlane::Of(World);
    if (!ScenePlane.bFlat)
    {
        return;
    }
    const FVector2 Low = ScenePlane.ToPlane(Min);
    const FVector2 High = ScenePlane.ToPlane(Max);
    World.Each<CCollider2DComponent, CTransformComponent>(
        [&ScenePlane, Low, High, &Out](FEntity Entity, const CCollider2DComponent& Collider, const CTransformComponent& Transform)
    {
        const float HalfLine = Collider.GetHalfLine();
        const float Reach = LBox2DLibrary::GetReach(Collider);
        const FVector2 Middle = ScenePlane.ToPlane(Transform.World.Location);
        if (Collider.bSensor || Middle.X + Reach < Low.X || Middle.Y + Reach < Low.Y || Middle.X - Reach > High.X || Middle.Y - Reach > High.Y
            || !Entity.IsActive())
        {
            return;
        }

        // A circle has its axis off the plane, and a box is as wide as it is deep there
        const bool bSide = ScenePlane.Plane == EScenePlane::Side;
        const auto Add = [&](FVector2 Offset, FVector2 Half, float Turn = 0.0f)
        {
            const bool bRound = Half == FVector2();
            const auto GetPlace = [&](const FTransform& Place)
            {
                const float Angle = ScenePlane.ToPlaneAngle(Place.Rotation);
                FTransform Made;
                Made.Location = ScenePlane.FromPlane(ScenePlane.ToPlane(Place.Location) + Offset.Rotated(Angle));
                Made.Rotation = !bRound ? ScenePlane.FromPlaneAngle(Angle + Turn) : bSide ? FQuat::FromAxisAngle(FVector::Right(), LMathLibrary::Pi * 0.5f) : FQuat();
                return Made;
            };
            FSolidBody& Body = Out.Emplace();
            Body.Entity = Entity;
            Body.Now = GetPlace(Transform.World);
            Body.Before = Transform.bMoved ? GetPlace(Transform.PreviousWorld) : Body.Now;
            Body.HalfSize = bRound ? FVector() : bSide ? FVector(HalfDepth, Half.X, Half.Y) : FVector(Half.X, Half.Y, HalfDepth);
            Body.Radius = bRound ? Collider.Radius : 0.0f;
            Body.HalfLength = bRound ? HalfDepth : 0.0f;
        };
        if (Collider.Shape == ECollider2DShape::Box)
        {
            Add(Collider.Offset, Collider.Size * 0.5f);
            return;
        }
        if (Collider.Shape == ECollider2DShape::Polygon)
        {
            // A thin wall along each side, inside of the outline
            const int32 Count = Collider.Points.Num();
            const float Inward = LPolygonsLibrary::GetArea(Collider.Points) > 0.0f ? HalfWall : -HalfWall;
            for (int32 Index = 0; Count >= 3 && Index < Count; ++Index)
            {
                const FVector2 Start = Collider.Points[Index];
                const FVector2 Side = Collider.Points[(Index + 1) % Count] - Start;
                const float Turn = Side.GetAngle();
                Add(Start + Side * 0.5f + FVector2(0.0f, Inward).Rotated(Turn), FVector2(Side.Length() * 0.5f, HalfWall), Turn);
            }
            return;
        }

        // A capsule is two circles and the box between them
        Add(Collider.Offset - FVector2(0.0f, HalfLine), FVector2());
        if (HalfLine > 0.0f)
        {
            Add(Collider.Offset + FVector2(0.0f, HalfLine), FVector2());
            Add(Collider.Offset, FVector2(Collider.Radius, HalfLine));
        }
    });

    // Of outlines, a thin wall along each side of the pieces that are near
    World.Each<COutlines2DComponent, CTransformComponent>(
        [&ScenePlane, Low, High, &Out](FEntity Entity, const COutlines2DComponent& Outlines, const CTransformComponent& Transform)
    {
        const FVector2 Place = ScenePlane.ToPlane(Transform.World.Location);
        const float Angle = ScenePlane.ToPlaneAngle(Transform.World.Rotation);
        for (const TSharedPtr<const FOutline2D>& Piece : Outlines.Pieces)
        {
            const FVector2 Middle = Piece.IsValid() ? Place + ((Piece->Min + Piece->Max) * 0.5f).Rotated(Angle) : FVector2();
            const float Reach = Piece.IsValid() ? (Piece->Max - Piece->Min).Length() * 0.5f : 0.0f;
            if (!Piece.IsValid() || Middle.X + Reach < Low.X || Middle.Y + Reach < Low.Y || Middle.X - Reach > High.X || Middle.Y - Reach > High.Y
                || !Entity.IsActive())
            {
                continue;
            }
            for (const FOutlineSide2D& Side : Piece->Sides)
            {
                const FVector2 Way = Side.To - Side.From;
                const float Turn = Way.GetAngle();
                const FVector2 Offset = Side.From + Way * 0.5f + FVector2(0.0f, HalfWall).Rotated(Turn);
                const auto GetPlace = [&](const FTransform& Moved)
                {
                    const float Turned = ScenePlane.ToPlaneAngle(Moved.Rotation);
                    FTransform Made;
                    Made.Location = ScenePlane.FromPlane(ScenePlane.ToPlane(Moved.Location) + Offset.Rotated(Turned));
                    Made.Rotation = ScenePlane.FromPlaneAngle(Turned + Turn);
                    return Made;
                };
                const float HalfLength = Way.Length() * 0.5f;
                FSolidBody& Body = Out.Emplace();
                Body.Entity = Entity;
                Body.Now = GetPlace(Transform.World);
                Body.Before = Transform.bMoved ? GetPlace(Transform.PreviousWorld) : Body.Now;
                Body.HalfSize = ScenePlane.Plane == EScenePlane::Side ? FVector(HalfDepth, HalfLength, HalfWall) : FVector(HalfLength, HalfWall, HalfDepth);
            }
        }
    });
}

TOptional<FCharacterBody> SPhysics2DSubsystem::FindCharacterBody(FEntity Entity) const
{
    // Seen from the side it stands as a capsule. Seen from above it is round
    const CCollider2DComponent* const Collider = Entity.FindComponent<CCollider2DComponent>();
    const CBody2DComponent* const Body = Entity.FindComponent<CBody2DComponent>();
    const bool bSide = Plane.Plane == EScenePlane::Side;
    if (!Plane.bFlat || Collider == nullptr || Body == nullptr || Body->Type != EBody2DType::Kinematic || (Collider->Shape != ECollider2DShape::Circle && (!bSide || Collider->Shape != ECollider2DShape::Capsule)))
    {
        return {};
    }
    const FVector2 Offset = Collider->Offset;
    return FCharacterBody(Collider->Radius, 2.0f * (Collider->Radius + Collider->GetHalfLine()),
        bSide ? FVector(0.0f, Offset.X, Offset.Y) : FVector(Offset.X, -Offset.Y, 0.0f), Body->GravityScale);
}

FCharacterMoved SPhysics2DSubsystem::MoveCharacter(const FCharacterMove& Move, float DeltaTime) const
{
    const int32* const Own = BodyIndices.Find(Move.Character.GetNumber());
    const MCapsuleSpace2D Space(*this, b2LoadWorldId(WorldId), Plane, Own != nullptr ? Bodies[*Own].BodyId : 0, Move);
    MCharacterMover Mover(Space, Move);
    return Plane.Plane == EScenePlane::Side ? Mover.Run(DeltaTime) : Mover.RunWithoutGround(DeltaTime);
}

TOptional<float> SPhysics2DSubsystem::Push(FEntity Entity, const FVector& Direction, float Speed, float MostImpulse)
{
    const FBody* const Body = FindDynamic(Entity);
    if (Body == nullptr)
    {
        return {};
    }
    const b2BodyId Id = b2LoadBodyId(Body->BodyId);
    const FVector2 Way = Plane.ToPlane(Direction);
    const float Before = FVector2::DotProduct(LBox2DLibrary::FromMeters(b2Body_GetLinearVelocity(Id)), Way);
    if (Speed > Before)
    {
        const float Impulse = LMathLibrary::Min((Speed - Before) * b2Body_GetMass(Id), MostImpulse);
        b2Body_ApplyLinearImpulseToCenter(Id, LBox2DLibrary::ToMeters(Way * Impulse), true);
    }
    return Before;
}

const SPhysics2DSubsystem::FBody* SPhysics2DSubsystem::FindDynamic(FEntity Entity) const
{
    const int32* const Index = BodyIndices.Find(Entity.GetNumber());
    const FBody* const Body = Index != nullptr ? &Bodies[*Index] : nullptr;
    return Body != nullptr && Body->Settings.IsSet() && Body->Settings->Type == EBody2DType::Dynamic ? Body : nullptr;
}

TOptional<FLooseBody> SPhysics2DSubsystem::FindLooseBody(FEntity Entity) const
{
    const FBody* const Body = FindDynamic(Entity);
    if (Body == nullptr)
    {
        return {};
    }
    const b2BodyId Id = b2LoadBodyId(Body->BodyId);
    const float Off = Plane.GetDepth(Body->Transform.Location);
    const b2Pos Middle = b2Body_GetWorldCenter(Id);
    FLooseBody Found;
    Found.bRests = !b2Body_IsAwake(Id);
    Found.Place = Body->Transform;
    Found.Place.Scale = FVector::One();
    Found.Place.Rotation = Plane.FromPlaneAngle(Plane.ToPlaneAngle(Body->Transform.Rotation));
    Found.Middle = Plane.FromPlane(LBox2DLibrary::FromMeters(b2ToVec2(Middle)), Off);
    Found.Mass = b2Body_GetMass(Id);
    Found.Velocity = Plane.FromPlane(Body->Velocity);
    Found.Turning = Plane.Plane == EScenePlane::Side ? FVector(Body->AngularVelocity, 0.0f, 0.0f) : FVector(0.0f, 0.0f, -Body->AngularVelocity);
    Found.GravityScale = Body->Settings->GravityScale;

    // Box2D's own space has the angle 0 to the right, and an entity that is not turned faces that way too, up to its axes
    b2ShapeId Shapes[MaxLooseShapes];
    const int32 Count = b2Body_GetShapes(Id, Shapes, MaxLooseShapes);
    FVector2 Low = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector2 High = Low * -1.0f;
    const auto Add = [&Low, &High](b2Vec2 Point, float Radius)
    {
        const FVector2 At = LBox2DLibrary::FromMeters(Point);
        const float Around = LBox2DLibrary::FromMeters(Radius);
        Low = FVector2(LMathLibrary::Min(Low.X, At.X - Around), LMathLibrary::Min(Low.Y, At.Y - Around));
        High = FVector2(LMathLibrary::Max(High.X, At.X + Around), LMathLibrary::Max(High.Y, At.Y + Around));
    };
    for (int32 Index = 0; Index < Count; ++Index)
    {
        switch (b2Shape_GetType(Shapes[Index]))
        {
        case b2_circleShape:
        {
            const b2Circle Circle = b2Shape_GetCircle(Shapes[Index]);
            Add(Circle.center, Circle.radius);
            break;
        }
        case b2_capsuleShape:
        {
            const b2Capsule Capsule = b2Shape_GetCapsule(Shapes[Index]);
            Add(Capsule.center1, Capsule.radius);
            Add(Capsule.center2, Capsule.radius);
            break;
        }
        case b2_polygonShape:
        {
            const b2Polygon Polygon = b2Shape_GetPolygon(Shapes[Index]);
            for (int32 Corner = 0; Corner < Polygon.count; ++Corner)
            {
                Add(Polygon.vertices[Corner], Polygon.radius);
            }
            break;
        }
        default: break;
        }
    }
    if (Low.X <= High.X)
    {
        const auto ToOwn = [this, &Found](FVector2 Point) { return Found.Place.Rotation.Inverse().RotateVector(Plane.FromPlane(Point.Rotated(Plane.ToPlaneAngle(Found.Place.Rotation)))); };
        const FVector One = ToOwn(Low);
        const FVector Other = ToOwn(High);
        Found.Min = FVector::Min(One, Other);
        Found.Max = FVector::Max(One, Other);
    }
    return Found;
}

void SPhysics2DSubsystem::AddForceAt(FEntity Entity, const FVector& Force, const FVector& Point)
{
    if (const FBody* const Body = FindDynamic(Entity))
    {
        b2Body_ApplyForce(b2LoadBodyId(Body->BodyId), LBox2DLibrary::ToMeters(Plane.ToPlane(Force)), b2ToPos(LBox2DLibrary::ToMeters(Plane.ToPlane(Point))), true);
    }
}

void SPhysics2DSubsystem::OverlapShapes(const FVector& Min, const FVector& Max, bool (*Found)(b2ShapeId Shape, void* Context), void* Context) const
{
    if (Plane.bFlat)
    {
        b2AABB Box;
        Box.lowerBound = LBox2DLibrary::ToMeters(Plane.ToPlane(Min));
        Box.upperBound = LBox2DLibrary::ToMeters(Plane.ToPlane(Max));
        b2World_OverlapAABB(b2LoadWorldId(WorldId), b2Pos_zero, Box, b2DefaultQueryFilter(), Found, Context);
    }
}

void SPhysics2DSubsystem::ReadEvents(MWorld& World)
{
    // Bodies that began or stopped touching, then sensors that a body went into or left
    Contacts.SetNum(0);
    Touches.StartStep();
    const b2WorldId Id = b2LoadWorldId(WorldId);
    const b2ContactEvents Reported = b2World_GetContactEvents(Id);
    for (const b2ContactBeginTouchEvent& Event :
        TArrayView<const b2ContactBeginTouchEvent>(Reported.beginEvents, Reported.beginCount))
    {
        const FEntity A = LBox2DLibrary::FindEntity(World, Event.shapeIdA);
        const FEntity B = LBox2DLibrary::FindEntity(World, Event.shapeIdB);
        if (Touches.SetTouching(A, B, true))
        {
            Contacts.Add(LBox2DLibrary::MakeContact(A, B, Event));
        }
    }
    for (const b2ContactEndTouchEvent& Event :
        TArrayView<const b2ContactEndTouchEvent>(Reported.endEvents, Reported.endCount))
    {
        Touches.SetTouching(LBox2DLibrary::FindEntity(World, Event.shapeIdA), LBox2DLibrary::FindEntity(World, Event.shapeIdB), false);
    }
    const b2SensorEvents Sensors = b2World_GetSensorEvents(Id);
    for (const b2SensorBeginTouchEvent& Event :
        TArrayView<const b2SensorBeginTouchEvent>(Sensors.beginEvents, Sensors.beginCount))
    {
        const FEntity Sensor = LBox2DLibrary::FindEntity(World, Event.sensorShapeId);
        const FEntity Visitor = LBox2DLibrary::FindEntity(World, Event.visitorShapeId);
        if (Touches.SetTouching(Sensor, Visitor, true))
        {
            Contacts.Add(LBox2DLibrary::MakeSensorContact(Sensor, Visitor, Event));
        }
    }
    for (const b2SensorEndTouchEvent& Event :
        TArrayView<const b2SensorEndTouchEvent>(Sensors.endEvents, Sensors.endCount))
    {
        Touches.SetTouching(
            LBox2DLibrary::FindEntity(World, Event.sensorShapeId), LBox2DLibrary::FindEntity(World, Event.visitorShapeId), false);
    }
    Touches.FinishStep();
}

void SPhysics2DSubsystem::FireEvents(MWorld& World)
{
    // Each side of each pair, in the order the physics reported them
    const TArray<FContact2D> Began(Contacts);
    for (const FContact2D& Contact : Began)
    {
        FireTouchBegin(World, Contact.A, FTouch2D(Contact.B, Contact.Point, Contact.Normal));
        FireTouchBegin(World, Contact.B, FTouch2D(Contact.A, Contact.Point, -Contact.Normal));
    }
    const TArray<MTouchingPairs::FPair> Stopped(Touches.GetEnded());
    for (const MTouchingPairs::FPair& Pair : Stopped)
    {
        FireTouchEnd(World, Pair.A, Pair.B);
        FireTouchEnd(World, Pair.B, Pair.A);
    }
}

void SPhysics2DSubsystem::FireTouchBegin(MWorld& World, FEntity Entity, const FTouch2D& Touch)
{
    if (const FBody2DEvents* const Events = Entity.FindComponent<FBody2DEvents>(); Events != nullptr && Touch.Other.IsValid())
    {
        Events->OnTouchBegin.Broadcast(World, Touch);
    }
}

void SPhysics2DSubsystem::FireTouchEnd(MWorld& World, FEntity Entity, FEntity Other)
{
    if (const FBody2DEvents* const Events = Entity.FindComponent<FBody2DEvents>(); Events != nullptr && Other.IsValid())
    {
        Events->OnTouchEnd.Broadcast(World, Other);
    }
}

bool SPhysics2DSubsystem::IsTouching(FEntity A, FEntity B) const
{
    return Touches.Contains(A, B);
}

TArray<FEntity> SPhysics2DSubsystem::GetTouching(FEntity Entity) const
{
    return Touches.GetTouching(Entity);
}

void SPhysics2DSubsystem::AddDebugBodies(FDebugBodies& Out) const
{
    for (const FBody& Body : Bodies)
    {
        const b2BodyId Id = b2LoadBodyId(Body.BodyId);
        FDebugBody Found;
        Found.Entity = Body.Entity;
        Found.bAwake = b2Body_GetType(Id) != b2_staticBody && b2Body_IsAwake(Id);
        Out.Bodies.Add(Found);
    }
    for (const MTouchingPairs::FPair& Touch : Touches.GetPairs())
    {
        // The sensor comes first, then what is in it
        const CCollider2DComponent* const Second = Touch.B.FindComponent<CCollider2DComponent>();
        const bool bSwap = Second != nullptr && Second->bSensor;
        const FEntity First = bSwap ? Touch.B : Touch.A;
        const CCollider2DComponent* const Collider = First.FindComponent<CCollider2DComponent>();
        Out.Contacts.Add(FDebugContact(First, bSwap ? Touch.A : Touch.B, Collider != nullptr && Collider->bSensor));
    }
}

void SPhysics2DSubsystem::DrawDebug(MWorld& World)
{
    SDebugDrawSubsystem* const Debug = World.FindSubsystem<SDebugDrawSubsystem>();
    if (Debug == nullptr)
    {
        return;
    }
    for (const FContact2D& Contact : Contacts)
    {
        LPhysics2DDebugLibrary::DrawContact(World, Plane, Contact);
    }
    if (Debug->IsShown(MDebugCategoryRegistry::Velocities))
    {
        for (const FBody& Body : Bodies)
        {
            if (Body.Settings.IsSet() && Body.Settings->Type != EBody2DType::Static)
            {
                LPhysics2DDebugLibrary::DrawVelocity(World, Plane, Body.Transform.Location, Body.Velocity);
            }
        }
    }
}
