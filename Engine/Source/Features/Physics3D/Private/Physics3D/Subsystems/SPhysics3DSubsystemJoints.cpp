#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"
#include "Physics3D/Libraries/LBox3DLibrary.h"

#include <box3d/box3d.h>

void SPhysics3DSubsystem::TakeJoints()
{
    for (const FEntity Entity : JointsToTake)
    {
        if (FBody* const Body = FindBody(Entity))
        {
            TakeWheel(*Body);
            TakeJoint(*Body);
        }
    }
    JointsToTake.SetNum(0);
}

void SPhysics3DSubsystem::TakeWheel(FBody& Body)
{
    const CWheel3DComponent* const Wheel = Body.Entity.FindComponent<CWheel3DComponent>();
    const FBody* const Parent = FindBody(Body.Entity.GetParent());
    const bool bDynamic = Body.Settings.IsSet() && Body.Settings->Type == EBody3DType::Dynamic;
    const bool bWanted =
        Wheel != nullptr && Parent != nullptr && bDynamic && b3Body_GetShapeCount(b3LoadBodyId(Body.BodyId)) > 0;
    const bool bAlive = Body.WheelJointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.WheelJointId));
    if (bAlive && bWanted && Body.WheelParentId == Parent->BodyId)
    {
        // Changed in place: a new joint would take the wheel's present turn and height as straight and at rest
        if (*Body.Wheel != *Wheel)
        {
            const b3JointId Joint = b3LoadJointId(Body.WheelJointId);
            LBox3DLibrary::SetWheel(Joint, *Wheel);
            b3Joint_WakeBodies(Joint);
            Body.Wheel = *Wheel;
        }
        return;
    }
    DestroyWheel(Body);
    if (!bWanted)
    {
        return;
    }

    // The wheel's frame lines up with the parent's where the wheel is now
    const b3WheelJointDef Definition = LBox3DLibrary::MakeWheelJointDef(Body.Entity.GetNumber(), b3LoadBodyId(Body.BodyId),
        Body.Transform, b3LoadBodyId(Parent->BodyId), Parent->Transform);
    const b3JointId Made = b3CreateWheelJoint(b3LoadWorldId(WorldId), &Definition);
    LBox3DLibrary::SetWheel(Made, *Wheel);
    Body.WheelJointId = b3StoreJointId(Made);
    Body.WheelParentId = Parent->BodyId;
    Body.Wheel = *Wheel;
}

void SPhysics3DSubsystem::TakeJoint(FBody& Body)
{
    const CJoint3DComponent* const Joint = Body.Entity.FindComponent<CJoint3DComponent>();
    uint64 OtherId = 0;
    const bool bWanted = Joint != nullptr && FindJointOther(Body, *Joint, OtherId);
    const bool bAlive = Body.JointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.JointId));
    if (bAlive && bWanted && OtherId == Body.JointOtherId && HasSameJoint(*Body.Joint, *Joint))
    {
        // Changed in place: a new joint would count the limits from where the hinge is open to now
        if (Joint->Type == EJoint3DType::Hinge && *Body.Joint != *Joint)
        {
            const b3JointId Hinge = b3LoadJointId(Body.JointId);
            LBox3DLibrary::SetHinge(Hinge, *Joint);
            b3Joint_WakeBodies(Hinge);
        }
        Body.Joint = *Joint;
        return;
    }
    DestroyJoint(Body);
    if (bWanted)
    {
        MakeJoint(Body, *Joint, OtherId);
    }
}

bool SPhysics3DSubsystem::FindJointOther(FBody& Body, const CJoint3DComponent& Joint, uint64& OutOtherId)
{
    OutOtherId = 0;
    if (!Joint.Other.IsSet())
    {
        const FBody* const Parent = FindBody(Body.Entity.GetParent());
        OutOtherId = Parent != nullptr ? Parent->BodyId : 0;
        return true;
    }

    // Without its other body, the joint waits for a body to be made, said once
    const FBody* const Other = FindBody(Joint.Other.Resolve(*Body.Entity.GetWorld()));
    const bool bFound = Other != nullptr && Other != &Body;
    OutOtherId = bFound ? Other->BodyId : 0;
    if (Other == nullptr && !WaitingJoints.Contains(Body.Entity))
    {
        WaitingJoints.Add(Body.Entity);
    }
    if (!bFound && !Body.bJointWarned)
    {
        Body.bJointWarned = true;
        LLogLibrary::Warning(LogPhysics3D,
            "The Joint 3D of '{}' holds on to itself, or to an entity without a body. Name another entity with a Body "
            "3D or a Collider 3D.",
            Body.Entity.GetName());
    }
    return bFound;
}

void SPhysics3DSubsystem::MakeJoint(FBody& Body, const CJoint3DComponent& Joint, uint64 OtherId)
{
    // The joint is where the entity is, its z axis along the hinge axis
    const b3BodyId Own = b3LoadBodyId(Body.BodyId);
    const b3WorldTransform Placed = b3Body_GetTransform(Own);
    const b3Quat Frame = LBox3DLibrary::GetFrameAlong(Joint.Type == EJoint3DType::Hinge ? Joint.Axis : FVector::Up());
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
    const auto Join = [&Body, &Joint, Own, Other, &Placed, &OtherPlaced, Frame](b3JointDef& Base)
    {
        Base.userData = LBox3DLibrary::ToUserData(Body.Entity.GetNumber());
        Base.bodyIdA = Other;
        Base.bodyIdB = Own;
        Base.localFrameA.p = b3InvRotateVector(OtherPlaced.q, b3SubPos(Placed.p, OtherPlaced.p));
        Base.localFrameA.q = b3InvMulQuat(OtherPlaced.q, b3MulQuat(Placed.q, Frame));
        Base.localFrameB.p = b3Vec3(0.0f, 0.0f, 0.0f);
        Base.localFrameB.q = Frame;
        Base.collideConnected = Joint.bCollideConnected;
    };
    if (Joint.Type == EJoint3DType::Fixed)
    {
        b3WeldJointDef Definition = b3DefaultWeldJointDef();
        Join(Definition.base);
        Body.JointId = b3StoreJointId(b3CreateWeldJoint(b3LoadWorldId(WorldId), &Definition));
    }
    else
    {
        b3RevoluteJointDef Definition = b3DefaultRevoluteJointDef();
        Join(Definition.base);
        const b3JointId Hinge = b3CreateRevoluteJoint(b3LoadWorldId(WorldId), &Definition);
        LBox3DLibrary::SetHinge(Hinge, Joint);
        Body.JointId = b3StoreJointId(Hinge);
    }
    Body.JointOtherId = OtherId;
    Body.Joint = Joint;
}

void SPhysics3DSubsystem::DestroyWheel(FBody& Body)
{
    if (Body.WheelJointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.WheelJointId)))
    {
        b3DestroyJoint(b3LoadJointId(Body.WheelJointId), true);
    }
    Body.WheelJointId = 0;
    Body.WheelParentId = 0;
    Body.Wheel = TOptional<CWheel3DComponent>();
}

void SPhysics3DSubsystem::DestroyJoint(FBody& Body)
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
    Body.Joint = TOptional<CJoint3DComponent>();
}

bool SPhysics3DSubsystem::HasSameJoint(const CJoint3DComponent& A, const CJoint3DComponent& B)
{
    return A.Type == B.Type && A.Other == B.Other && A.Axis == B.Axis && A.bCollideConnected == B.bCollideConnected;
}

float SPhysics3DSubsystem::GetWheelSpinSpeed(FEntity Wheel) const
{
    const FBody* const Body = FindBody(Wheel);
    if (Body == nullptr || Body->WheelJointId == 0 || !b3Joint_IsValid(b3LoadJointId(Body->WheelJointId)))
    {
        return 0.0f;
    }
    return LMathLibrary::RadiansToDegrees(b3WheelJoint_GetSpinSpeed(b3LoadJointId(Body->WheelJointId)));
}
