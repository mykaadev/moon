#include "Physics2D/Objects/MJoints2D.h"


#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogPhysics2D = FLogCategory("Physics2D");

void MJoints2D::Add(FEntity Entity)
{
    if (!Indices.Contains(Entity.GetNumber()))
    {
        Indices.Add(Entity.GetNumber(), Joints.Num());
        FJoint Joint;
        Joint.Entity = Entity;
        Joints.Add(MoveTemp(Joint));
    }
}

void MJoints2D::RemoveAt(int32 Index)
{
    Release(Joints[Index]);
    Forget(Joints[Index]);
    Indices.Remove(Joints[Index].Entity.GetNumber());
    Joints.RemoveAtSwap(Index);
    if (Index < Joints.Num())
    {
        Indices.Add(Joints[Index].Entity.GetNumber(), Index);
    }
}

void MJoints2D::Follow(MWorld& World, b2WorldId Physics, const FFindBody& FindBody)
{
    // From the last on, as the last takes the place of one that goes
    for (int32 Index = Joints.Num() - 1; Index >= 0; --Index)
    {
        FJoint& Joint = Joints[Index];
        const CJoint2DComponent* const Wanted = Joint.Entity.IsValid() ? Joint.Entity.FindComponent<CJoint2DComponent>() : nullptr;
        if (Wanted == nullptr)
        {
            RemoveAt(Index);
            continue;
        }

        // What it holds on to: the entity that it names, or the parent, or the world
        const bool bNamed = Wanted->Other.IsSet();
        const FEntity Named = bNamed ? Wanted->Other.Resolve(World) : Joint.Entity.GetParent();
        const b2BodyId Own = FindBody(Joint.Entity);
        const b2BodyId OtherBody = Named.IsValid() ? FindBody(Named) : b2_nullBodyId;
        const bool bHasOther = B2_IS_NON_NULL(OtherBody);
        const FEntity Other = bHasOther ? Named : FEntity();
        if (B2_IS_NULL(Own) || (bNamed && (!bHasOther || Other == Joint.Entity)))
        {
            Release(Joint);
            if (B2_IS_NON_NULL(Own))
            {
                Warn(Joint);
            }
            continue;
        }
        if (Other != Joint.Other)
        {
            Release(Joint);
            Forget(Joint);
            Joint.Other = Other;
        }

        // A joint goes with its bodies, and changes in place while they stay
        const bool bSame = B2_IS_NON_NULL(Joint.Id) && b2Joint_IsValid(Joint.Id) && Joint.Settings.Type == Wanted->Type
            && Joint.Settings.bCollideConnected == Wanted->bCollideConnected;
        if (!bSame)
        {
            Release(Joint);
            Make(Joint, Physics, *Wanted, Own, OtherBody);
        }
        else if (Joint.Settings != *Wanted && Wanted->Type == EJoint2DType::Hinge)
        {
            SetHinge(Joint.Id, *Wanted);
            b2Joint_WakeBodies(Joint.Id);
        }
        Joint.Settings = *Wanted;
    }
}

void MJoints2D::Make(FJoint& Joint, b2WorldId Physics, const CJoint2DComponent& Wanted, b2BodyId Own, b2BodyId OtherBody)
{
    // The joint is where the entity is
    const b2WorldTransform Placed = b2Body_GetTransform(Own);
    b2BodyId Other = OtherBody;
    if (B2_IS_NULL(Other))
    {
        if (B2_IS_NULL(Joint.Anchor))
        {
            b2BodyDef Anchor = b2DefaultBodyDef();
            Anchor.position = Placed.p;
            Anchor.rotation = Placed.q;
            Joint.Anchor = b2CreateBody(Physics, &Anchor);
        }
        Other = Joint.Anchor;
    }
    if (!Joint.Place.IsSet())
    {
        Joint.Place = b2InvMulWorldTransforms(b2Body_GetTransform(Other), Placed);
    }
    const auto Join = [&](b2JointDef& Base)
    {
        Base.bodyIdA = Other;
        Base.bodyIdB = Own;
        Base.localFrameA = *Joint.Place;
        Base.localFrameB = b2Transform_identity;
        Base.collideConnected = Wanted.bCollideConnected;
    };
    if (Wanted.Type == EJoint2DType::Fixed)
    {
        b2WeldJointDef Definition = b2DefaultWeldJointDef();
        Join(Definition.base);
        Joint.Id = b2CreateWeldJoint(Physics, &Definition);
        return;
    }
    b2RevoluteJointDef Definition = b2DefaultRevoluteJointDef();
    Join(Definition.base);
    Joint.Id = b2CreateRevoluteJoint(Physics, &Definition);
    SetHinge(Joint.Id, Wanted);
}

void MJoints2D::SetHinge(b2JointId Id, const CJoint2DComponent& Settings)
{
    b2RevoluteJoint_EnableLimit(Id, Settings.bLimited);
    b2RevoluteJoint_SetLimits(Id, LMathLibrary::DegreesToRadians(LMathLibrary::Min(Settings.LowerAngle, 0.0f)),
        LMathLibrary::DegreesToRadians(LMathLibrary::Max(Settings.UpperAngle, 0.0f)));
    b2RevoluteJoint_EnableMotor(Id, Settings.MaxMotorTorque > 0.0f);
    b2RevoluteJoint_SetMaxMotorTorque(Id, Settings.MaxMotorTorque);
    b2RevoluteJoint_SetTargetMotorSpeed(Id, LMathLibrary::DegreesToRadians(Settings.MotorSpeed));
}

void MJoints2D::Release(FJoint& Joint)
{
    if (B2_IS_NON_NULL(Joint.Id) && b2Joint_IsValid(Joint.Id))
    {
        // What it held falls, also when it sleeps
        b2Joint_WakeBodies(Joint.Id);
        b2DestroyJoint(Joint.Id);
    }
    Joint.Id = b2_nullJointId;
}

void MJoints2D::Forget(FJoint& Joint)
{
    if (B2_IS_NON_NULL(Joint.Anchor))
    {
        b2DestroyBody(Joint.Anchor);
    }
    Joint.Anchor = b2_nullBodyId;
    Joint.Place = TOptional<b2Transform>();
    Joint.Other = FEntity();
}

void MJoints2D::Clear()
{
    for (FJoint& Joint : Joints)
    {
        Release(Joint);
        Forget(Joint);
    }
}

void MJoints2D::Shift(b2Vec2 Offset)
{
    for (const FJoint& Joint : Joints)
    {
        if (B2_IS_NON_NULL(Joint.Anchor))
        {
            const b2WorldTransform Placed = b2Body_GetTransform(Joint.Anchor);
            b2Body_SetTransform(Joint.Anchor, b2OffsetPos(Placed.p, b2Neg(Offset)), Placed.q);
        }
    }
}

void MJoints2D::Warn(FJoint& Joint)
{
    if (Joint.bWarned)
    {
        return;
    }
    Joint.bWarned = true;
    LLogLibrary::Warning(LogPhysics2D,
        "The Joint 2D of '{}' holds on to itself, or to an entity without a body. Name another entity with a Body 2D or a Collider 2D.",
        Joint.Entity.GetName());
}
