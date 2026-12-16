#include "Cart/MCart.h"

#include "Audio/MSoundPlayer.h"
#include "Cameras/MFollowCamera.h"
#include "Characters/MCharacter.h"
#include "Characters/MPlayerControl.h"
#include "Input/MInput.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Round/MRound.h"

/** The input context of the player, which the cart uses too */
static constexpr FStringView PlayContext = "Play";

/** How far beside the cart the driver gets out, in centimeters */
static constexpr float ExitDistance = 220.0f;

void MCart::OnSetup()
{
    Sounds = GetWorld().FindSubsystem<MSoundPlayer>();
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        UseAction = Input->FindAction("Use");
        MoveAction = Input->FindAction("Move");
    }
}

void MCart::OnUpdate(float /*DeltaTime*/)
{
    const MEntity Near = HasDriver() ? MEntity() : FindNearPlayer();
    ShowHint(HasDriver() ? "Drive with the walk keys. Press E to get out." : Near.IsValid() ? "Press E to drive the cart." : "");
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(EngineLoop, EngineSound, HasDriver());
    }
    if (Input == nullptr || !UseAction.IsValid() || !MoveAction.IsValid())
    {
        return;
    }
    if (HasDriver())
    {
        // The Player Control of the driver turns the context off one step after the driver got in
        Input->ActivateContext(PlayContext);
        const FVector2 Asked = Input->GetAxis2D(MoveAction);
        Drive(Asked.Y, Asked.X);
    }
    if (!Input->WasActionPressed(UseAction))
    {
        return;
    }
    if (HasDriver())
    {
        Leave();
    }
    else if (Near.IsValid())
    {
        Enter(Near);
    }
}

void MCart::OnFixedUpdate(float /*FixedDeltaTime*/)
{
    const bool bDriven = HasDriver() && Throttle != 0.0f;
    for (const MEntity Child : GetEntity().GetChildren())
    {
        if (FWheel3DComponent* const Wheel = Child.FindComponentToEdit<FWheel3DComponent>())
        {
            Wheel->MotorSpeed = bDriven ? Throttle * WheelSpeed : 0.0f;
            Wheel->MaxMotorTorque = bDriven ? DriveTorque : BrakeTorque;
            Wheel->SteeringAngle = Wheel->bSteering ? Steer * SteeringAngle : 0.0f;
        }
    }
}

void MCart::OnDisable()
{
    ShowHint("");
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(EngineLoop, EngineSound, false);
    }
    if (HasDriver() && Input != nullptr)
    {
        Input->DeactivateContext(PlayContext);
    }
}

void MCart::Enter(MEntity Player)
{
    if (HasDriver())
    {
        return;
    }
    Driver = Player;
    Driver.SetActive(false);
    SetCameraTarget(GetEntity());
}

void MCart::Leave()
{
    if (!HasDriver())
    {
        return;
    }
    const FTransform Place = GetEntity().ComputeWorldTransform();
    const FVector Left = Place.Rotation.GetYawOnly().RotateVector(FVector::Right()) * -ExitDistance;
    Driver.FindBehavior<MCharacter>()->Teleport(Place.Location + Left);
    Driver.SetActive(true);
    Driver = MEntity();
    Drive(0.0f, 0.0f);
    SetCameraTarget(MEntity());
}

void MCart::Drive(float InThrottle, float InSteer)
{
    Throttle = FMath::Clamp(InThrottle, -1.0f, 1.0f);
    Steer = FMath::Clamp(InSteer, -1.0f, 1.0f);
}

MEntity MCart::FindNearPlayer() const
{
    const MPlayerControl* const Player = MPlayerControl::FindPlayer(GetWorld());
    if (Player == nullptr || Player->GetEntity().FindBehavior<MCharacter>() == nullptr)
    {
        return {};
    }
    const FVector Away = Player->GetEntity().ComputeWorldTransform().Location - GetEntity().ComputeWorldTransform().Location;
    return Away.Length() <= EnterDistance ? Player->GetEntity() : MEntity();
}

void MCart::ShowHint(FStringView Text)
{
    MRound* const Round = GetWorld().FindSubsystem<MRound>();
    if (Round == nullptr || Hint == Text)
    {
        return;
    }
    Round->HideHint(Hint);
    Hint = FString(Text);
    if (!Hint.IsEmpty())
    {
        Round->ShowHint(Hint);
    }
}

void MCart::SetCameraTarget(MEntity Target) const
{
    const MEntity Camera = GetWorld().FindViewCamera();
    MFollowCamera* const Follow = Camera.IsValid() ? Camera.FindBehavior<MFollowCamera>() : nullptr;
    if (Follow != nullptr)
    {
        Follow->Follow(Target);
    }
}
