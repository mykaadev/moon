#include "Ship/MShipController.h"

#include "Audio/MSoundPlayer.h"
#include "Input/MInput.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Run/Library/FMiningRules.h"
#include "Run/MMiningRun.h"

void MShipController::OnSetup()
{
    Run = GetWorld().FindSubsystem<MMiningRun>();
    Input = GetWorld().FindSubsystem<MInput>();
    Sounds = GetWorld().FindSubsystem<MSoundPlayer>();
    GetEntity().FindOrAddComponent<FBody2DEvents>().OnTouchBegin.Add(this, &MShipController::OnTouchBegin);
    if (Input != nullptr)
    {
        TurnAction = Input->FindAction("Turn");
        ThrustAction = Input->FindAction("Thrust");
        BrakeAction = Input->FindAction("Brake");
        MineAction = Input->FindAction("Mine");
    }
}

void MShipController::OnFixedUpdate(float FixedDeltaTime)
{
    if (Run == nullptr || !Run->IsActive())
    {
        bThrusting = false;
        Turning = 0.0f;
        if (Sounds != nullptr)
        {
            Sounds->SetLooping(ThrustLoop, ThrustSound, false);
        }
        return;
    }
    if (bReadsInput && Input != nullptr)
    {
        Controls = {
            .Turn = Input->GetAxis(TurnAction),
            .bThrust = Input->IsActionActive(ThrustAction),
            .bBrake = Input->IsActionActive(BrakeAction),
            .bMine = Input->IsActionActive(MineAction),
        };
    }

    // The physics moves the ship, and bounces it off the walls and the rocks
    FBody2DComponent& Body = GetEntity().EditComponent<FBody2DComponent>();
    Turning = FMath::Clamp(Controls.Turn, -1.0f, 1.0f);
    Body.AngularVelocity = Turning * TurnRate;
    bThrusting = Controls.bThrust;
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(ThrustLoop, ThrustSound, bThrusting);
    }
    if (Controls.bThrust)
    {
        Body.Velocity += FVector2::FromAngle(FMiningRules::GetAngle(GetEntity())) * (Thrust * FixedDeltaTime);
    }
    else
    {
        Body.Velocity *= FMath::Exp(-Drag * FixedDeltaTime);
    }
    if (Controls.bBrake)
    {
        const float Speed = Body.Velocity.Length();
        const float NewSpeed = FMath::Max(0.0f, Speed - Brake * FixedDeltaTime);
        Body.Velocity = Body.Velocity.GetSafeNormal() * NewSpeed;
    }
    const float Speed = Body.Velocity.Length();
    if (Speed > TopSpeed)
    {
        Body.Velocity *= TopSpeed / Speed;
    }
}

void MShipController::OnDisable()
{
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(ThrustLoop, ThrustSound, false);
    }
}

void MShipController::OnTouchBegin(const FTouch2D& Touch)
{
    const FCollider2DComponent* const Collider = Touch.Other.FindComponent<FCollider2DComponent>();
    if (Sounds == nullptr || Run == nullptr || !Run->IsActive() || (Collider != nullptr && Collider->bSensor))
    {
        return;
    }
    const float Speed = GetEntity().GetComponent<FBody2DComponent>().Velocity.Length();
    Sounds->Play(BumpSound, Touch.Point, FMath::Clamp(Speed / 600.0f, 0.25f, 1.0f));
}
