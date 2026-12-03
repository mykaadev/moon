#include "Ship/MShipController.h"

#include "Input/MInput.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Run/Library/FMiningRules.h"
#include "Run/MMiningRun.h"

void MShipController::OnSetup()
{
    Run = GetWorld().GetSubsystem<MMiningRun>();
    Input = GetWorld().GetSubsystem<MInput>();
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
        return;
    }
    if (bReadsInput && Input != nullptr)
    {
        Controls = {.Turn = Input->GetAxis(TurnAction), .bThrust = Input->IsActionActive(ThrustAction), .bBrake = Input->IsActionActive(BrakeAction), .bMine = Input->IsActionActive(MineAction)};
    }

    // The physics moves the ship, and bounces it off the walls and the rocks
    FBody2DComponent& Body = GetEntity().Get<FBody2DComponent>();
    Body.AngularVelocity = FMath::Clamp(Controls.Turn, -1.0f, 1.0f) * MMiningRun::ShipTurnRateDegrees;
    bThrusting = Controls.bThrust;
    if (Controls.bThrust)
    {
        Body.Velocity += FVector2::FromAngle(FMiningRules::GetAngle(GetEntity())) * (MMiningRun::ShipThrust * FixedDeltaTime);
    }
    else
    {
        Body.Velocity *= FMath::Exp(-MMiningRun::ShipDrag * FixedDeltaTime);
    }
    if (Controls.bBrake)
    {
        const float Speed = Body.Velocity.Length();
        const float NewSpeed = FMath::Max(0.0f, Speed - MMiningRun::ShipBrake * FixedDeltaTime);
        Body.Velocity = Body.Velocity.GetSafeNormal() * NewSpeed;
    }
    const float Speed = Body.Velocity.Length();
    if (Speed > MMiningRun::ShipTopSpeed)
    {
        Body.Velocity *= MMiningRun::ShipTopSpeed / Speed;
    }
}
