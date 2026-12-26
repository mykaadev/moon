#pragma once

#include "Animation/AnimationGraphs/Types/EAnimationLoop.h"
#include "Animation/AnimationGraphs/Types/FAnimationNode.h"
#include "Animation/AnimationGraphs/Types/FPoseShare.h"

// Shows a part of each of two animations
struct MSTRUCT(DisplayName("Blend"), Tooltip("Shows a pose between two animations, such as a walk and a tired walk")) FBlendNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, Tooltip("How much of the second one shows in place of the first one"))
    FPoseShare Share;

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Models; }
    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// One of the sequences of a Blend Space node
struct MSTRUCT(DisplayName("Point")) FBlendPoint final
{
    MPROPERTY(EditAnywhere, Options("AnimationGraphSequences"))
    FString Sequence;

    /** Where only this one shows: the value along X, and the second value along Y */
    MPROPERTY(EditAnywhere, Tooltip("Where only this one shows: X is the value, and Y the second value"))
    FVector2 At;
};

// Mixes sequences by one value, or by two
struct MSTRUCT(DisplayName("Blend Space"), Tooltip("Mixes sequences by one or two values, such as Idle, Walk and Run by Speed. Their steps stay together")) FBlendSpaceNode final : public FAnimationNode
{
public: // Functions
    /** Where the values of Values stand between the points. Find gives a value by its name, or null */
    [[nodiscard]] FVector2 FindPlace(const TFunction<const struct FNamedValue*(FStringView)>& Find) const;

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Models; }
    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void AddSequenceNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;

public: // Variables
    /** A number, or a direction, which gives both values: X is ahead and Y to the right */
    MPROPERTY(EditAnywhere, Options("AnimationGraphSpaces"), Tooltip("A number of the graph, such as Speed. Or a direction, which is two values at once: X is ahead and Y to the right"))
    FString Value;

    MPROPERTY(EditAnywhere, DisplayName("Second Value"), Options("AnimationGraphNumbers"), Tooltip("A number for the Y of the points. Empty when the points lie on one line"))
    FString SecondValue;

    MPROPERTY(EditAnywhere)
    TArray<FBlendPoint> Points;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long it takes to follow a value that changes at once"))
    float Smooth = 0.2f;

    MPROPERTY(EditAnywhere, Tooltip("2 plays twice as fast, and a negative number plays backwards"))
    float Speed = 1.0f;

    MPROPERTY(EditAnywhere)
    EAnimationLoop Loop = EAnimationLoop::AsTheSequence;
};

// Shows another animation on a part of the body
struct MSTRUCT(DisplayName("Layer From Bone"), Tooltip("Shows another animation from one bone on, such as arms that strike while the legs walk")) FLayerFromBoneNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, Options("AnimationGraphBones"), Tooltip("The bone where the other animation starts. All that hangs from it shows it too"))
    FString Bone;

    MPROPERTY(EditAnywhere, Tooltip("How much of the other animation shows there"))
    FPoseShare Share;

    /** True to keep the way that the bone faces in the other animation, whatever the body below it does */
    MPROPERTY(EditAnywhere, DisplayName("Keep Aim"), Tooltip("Keeps the way that the bone faces in the other animation, whatever the legs and the hips do. Good for aiming"))
    bool bKeepAim = false;

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Models; }
    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void AddBoneNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// What an animation that is added changes
enum class EAdditiveFrom : uint8
{
    ItsStart, // what it changes from its own first moment on
    RestPose, // what it changes from the pose of the model without an animation
};

// Puts the movement of one animation on top of another
struct MSTRUCT(DisplayName("Additive"), Tooltip("Adds a movement on top of another one, such as a hit or a breath while the character walks")) FAdditiveNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, Tooltip("How much of the movement is added"))
    FPoseShare Share;

    MPROPERTY(EditAnywhere, Tooltip("What counts as the movement: all that it changes from its own first moment on, or from the pose of the model without an animation"))
    EAdditiveFrom From = EAdditiveFrom::ItsStart;

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Models; }
    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// Bends an arm or a leg so that its end gets to a place
struct MSTRUCT(DisplayName("Two Bone IK"), Tooltip("Bends an arm or a leg so that the hand or the foot gets to a place, such as a door handle")) FTwoBoneNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, Options("AnimationGraphBones"), Tooltip("The hand or the foot. The two bones above it bend"))
    FString Bone;

    MPROPERTY(EditAnywhere, Options("AnimationGraphPlaces"), Tooltip("A place of the graph that it gets to. Empty to use Target Bone"))
    FString Target;

    MPROPERTY(EditAnywhere, DisplayName("Target Bone"), Options("AnimationGraphBones"), Tooltip("Without a target: a bone or a socket of the same model that it gets to, such as the handle of what the other hand holds"))
    FString TargetBone;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far beside the target it gets to. With Target Bone it turns with that bone"))
    FVector Offset;

    /** The way that the elbow or the knee goes: X ahead, Y to the right, Z up */
    MPROPERTY(EditAnywhere, DisplayName("Bend To"), Tooltip("The way that the elbow or the knee goes: X is ahead, Y to the right and Z up. 0, 0, 0 for where the animation has it"))
    FVector BendTo;

    MPROPERTY(EditAnywhere, Tooltip("How far it goes from where the animation has it to the target"))
    FPoseShare Share;

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Models; }
    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void AddBoneNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};
