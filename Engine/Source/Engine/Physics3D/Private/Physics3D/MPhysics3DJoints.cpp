#include "Physics3D/MPhysics3D.h"

#include "Physics3D/Library/FBox3D.h"

#include <box3d/box3d.h>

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
    const bool bAlive = Body.WheelJointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.WheelJointId));
    const float Travel = bWanted && Wheel->SuspensionFrequency > 0.0f ? Wheel->SuspensionTravel / CentimetersPerMeter : 0.0f;
    const float MaxSteering = bWanted ? FMath::DegreesToRadians(Wheel->MaxSteeringAngle) : 0.0f;
    const float Steering = bWanted ? FMath::Clamp(FMath::DegreesToRadians(Wheel->SteeringAngle), -MaxSteering, MaxSteering) : 0.0f;
    if (bAlive && bWanted && Body.WheelParentId == Parent->BodyId && HasSameJoint(*Body.Wheel, *Wheel))
    {
        // Only what gameplay drives with changed
        FBox3D::SetChangedWheelDrive(b3LoadJointId(Body.WheelJointId), *Body.Wheel, *Wheel, Steering);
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
    const FJoint3DComponent* const Joint = Body.Entity.Find<FJoint3DComponent>();
    uint64 OtherId = 0;
    const bool bWanted = Joint != nullptr && FindJointOther(Body, *Joint, OtherId);
    const bool bAlive = Body.JointId != 0 && b3Joint_IsValid(b3LoadJointId(Body.JointId));
    if (bAlive && bWanted && OtherId == Body.JointOtherId && HasSameJoint(*Body.Joint, *Joint))
    {
        // Only what gameplay drives a hinge with changed
        FBox3D::SetChangedHingeDrive(b3LoadJointId(Body.JointId), *Body.Joint, *Joint);
        Body.Joint = *Joint;
        return;
    }
    DestroyJoint(Body);
    if (bWanted)
    {
        MakeJoint(Body, *Joint, OtherId);
    }
}

bool MPhysics3D::FindJointOther(FBody& Body, const FJoint3DComponent& Joint, uint64& OutOtherId)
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
        FLog::Warning(LogPhysics3D, "The Joint 3D of '{}' holds on to itself, or to an entity without a body. Name another entity with a Body 3D or a Collider 3D.", Body.Entity.GetName());
    }
    return bFound;
}

void MPhysics3D::MakeJoint(FBody& Body, const FJoint3DComponent& Joint, uint64 OtherId)
{
    // The joint is where the entity is, its z axis along the hinge's axis; on the other body, the same frame where it is now
    const b3BodyId Own = b3LoadBodyId(Body.BodyId);
    const b3WorldTransform Placed = b3Body_GetTransform(Own);
    const b3Quat Frame = FBox3D::GetFrameAlong(Joint.Type == EJoint3DType::Hinge ? Joint.Axis : FVector::Up());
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
        Definition.enableLimit = Joint.bLimited;
        Definition.lowerAngle = FMath::DegreesToRadians(FMath::Min(Joint.LowerAngle, 0.0f));
        Definition.upperAngle = FMath::DegreesToRadians(FMath::Max(Joint.UpperAngle, 0.0f));
        Definition.enableMotor = Joint.MaxMotorTorque > 0.0f;
        Definition.maxMotorTorque = Joint.MaxMotorTorque;
        Definition.motorSpeed = FMath::DegreesToRadians(Joint.MotorSpeed);
        Body.JointId = b3StoreJointId(b3CreateRevoluteJoint(b3LoadWorldId(WorldId), &Definition));
    }
    Body.JointOtherId = OtherId;
    Body.Joint = Joint;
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

float MPhysics3D::GetWheelSpinSpeed(MEntity Wheel) const
{
    const FBody* const Body = FindBody(Wheel);
    if (Body == nullptr || Body->WheelJointId == 0 || !b3Joint_IsValid(b3LoadJointId(Body->WheelJointId)))
    {
        return 0.0f;
    }
    return FMath::RadiansToDegrees(b3WheelJoint_GetSpinSpeed(b3LoadJointId(Body->WheelJointId)));
}
