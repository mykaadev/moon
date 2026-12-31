#pragma once

#include "Core/CoreMinimal.h"
#include "Gameplay/Types/FGameplayActions.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Types/FEntityRef.h"

// Moves its entity's camera behind another entity, as in a third-person game. In a 2D scene it goes along on the plane, and keeps its own depth
// and the way it looks
class BFollowCameraBehavior final : public BBehavior
{
public: // Functions
    /** Constructor */
    BFollowCameraBehavior();

    //~ Begin BBehavior
    void OnSetup() override;
    void OnEnable() override;
    void OnUpdate(float DeltaTime) override;
    void OnOriginShifted(const FVector& Offset) override;
    //~ End BBehavior

    /** Follows NewTarget from now on, jumping straight to it; an invalid handle returns to Target */
    void Follow(FEntity NewTarget) { Chosen = NewTarget; }

    /** Looks along InYaw about up and InPitch above level from now on, in degrees */
    void Look(float InYaw, float InPitch);

private: // Functions
    /** Finds what to follow, and says once when there is nothing for a while */
    void UpdateTarget(float DeltaTime);

    /** What to follow now; an invalid handle for nothing */
    [[nodiscard]] FEntity FindTarget() const;

    /** Turns by the player's Look action while in control */
    void TurnByPlayer();

    /** Puts the camera at Place, turned by Rotation, from this frame on */
    void Show(const FVector& Place, const FQuat& Rotation);

    /** Where a ball of the camera's size that goes from From to To stops */
    [[nodiscard]] FVector Sweep(const FVector& From, const FVector& To) const;

private: // Variables
    /** What it follows; empty for the player */
    MPROPERTY(EditAnywhere, Tooltip("Empty follows the player"))
    FEntityRef Target;

    /** How far behind it stays, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Distance = 450.0f;

    /** How high above the target's feet the point is that it turns around, in centimeters */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"),
        Tooltip("The point it turns around, above the target's feet. Keep it inside the target's collider. In a 2D scene that is seen from the side, the middle of the picture"))
    float Height = 150.0f;

    /** The lowest and the highest it looks, in degrees above level */
    MPROPERTY(EditAnywhere, Units("\xC2\xB0"), Tooltip("The lowest and the highest it looks"))
    FVector2 PitchRange = FVector2(-75.0f, 60.0f);

    /** How fast it catches up with the target, per second: higher is stiffer, 0 does not lag */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Tooltip("Per second. Higher is stiffer; 0 does not lag"))
    float FollowRate = 18.0f;

    /** The radius of the ball that keeps it out of walls, in centimeters */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(1.0f), Units("cm"))
    float CollisionRadius = 20.0f;

    /** A collider layer that it looks through, such as the crates'; empty for none */
    MPROPERTY(EditAnywhere, Advanced, Suggestions("Collider3D.Layer"), Tooltip("A collider layer that it looks through, such as crates"))
    FString PassedLayer;

    /** The input action that turns it: X to the right and Y up */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Look Action"), Suggestions("InputActions"))
    FString LookName = FString(FGameplayActions::Look);

    /** The input context that must be on for the player to turn it */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Context"), Suggestions("InputContexts"))
    FString ContextName = FString(FGameplayActions::Play);

    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** Turns it */
    FInputActionId LookAction;

    /** What code asked it to follow */
    FEntity Chosen;

    /** What it follows */
    FEntity Followed;

    /** The point above the target in the last frame, in centimeters */
    FVector LastPivot;

    /** The point it turns around, which lags behind, in centimeters */
    FVector Pivot;

    /** The way it looks, in degrees about up */
    float Yaw = 0.0f;

    /** The way it looks, in degrees above level */
    float Pitch = 0.0f;

    /** How far behind it is, in centimeters */
    float Reach = 0.0f;

    /** How long there was nothing to follow, in seconds */
    float LostTime = 0.0f;

    /** True once it said that there is nothing to follow */
    bool bWarned = false;

    /** True when the next frame jumps to its place instead of catching up */
    bool bJump = true;
};