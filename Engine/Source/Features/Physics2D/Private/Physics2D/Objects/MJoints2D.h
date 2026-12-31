#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Components/CJoint2DComponent.h"
#include "World/Types/TEntityMap.h"

#include <box2d/box2d.h>

// The joints of a world's 2D physics. A joint outlives its bodies: when one of them is made again, it is held as it was placed first,
// so a hinge that is half open keeps its limits
class MJoints2D final
{
public: // Types
    /** Gives the physics body of an entity, or a null id when it has none */
    using FFindBody = TFunction<b2BodyId(FEntity Entity)>;

public: // Functions
    /** True while there is no joint */
    [[nodiscard]] bool IsEmpty() const { return Joints.IsEmpty(); }

    /** Follows the Joint 2D of Entity from now on, until it loses it */
    void Add(FEntity Entity);

    /** Makes, changes and removes joints in Physics so they are as their entities say. Only needed once a body, a joint or a parent
        changed */
    void Follow(MWorld& World, b2WorldId Physics, const FFindBody& FindBody);

    /** Forgets where the joints were placed, and lets go of what they hold */
    void Clear();

    /** Moves what holds on to the world by Offset, in meters, with the world's origin */
    void Shift(b2Vec2 Offset);

private: // Types
    /** A joint, and what it was made of */
    struct FJoint
    {
        /** The entity with the Joint 2D */
        FEntity Entity;

        /** The entity whose body it holds on to; none for the world */
        FEntity Other;

        /** The joint; null while one of its bodies is missing */
        b2JointId Id = b2_nullJointId;

        /** What it holds on to in the world, when there is no other body */
        b2BodyId Anchor = b2_nullBodyId;

        /** Where it is on the other body, from when it was placed; unset until it is made first */
        TOptional<b2Transform> Place;

        /** The settings that it has */
        CJoint2DComponent Settings;

        /** True once it was told that its other entity has no body */
        bool bWarned = false;
    };

private: // Functions
    /** Removes the joint at Index in Joints; the last joint takes its place */
    void RemoveAt(int32 Index);

    /** Makes Joint as Wanted says, between Own and OtherBody, which is null for the world */
    static void Make(FJoint& Joint, b2WorldId Physics, const CJoint2DComponent& Wanted, b2BodyId Own, b2BodyId OtherBody);

    /** Gives the hinge Id the motor and the limits of Settings */
    static void SetHinge(b2JointId Id, const CJoint2DComponent& Settings);

    /** Removes the physics joint of Joint, when it still has one */
    static void Release(FJoint& Joint);

    /** Forgets where Joint was placed and what it holds on to in the world */
    static void Forget(FJoint& Joint);

    /** Says once that Joint has nothing to hold on to */
    static void Warn(FJoint& Joint);

private: // Variables
    /** The joints; the last takes the place of a removed one */
    TArray<FJoint> Joints;

    /** Where each entity's joint is in Joints, by the entity's number */
    TEntityMap<int32> Indices;
};
