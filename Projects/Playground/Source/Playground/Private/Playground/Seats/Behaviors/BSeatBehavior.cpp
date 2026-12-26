#include "Playground/Seats/Behaviors/BSeatBehavior.h"

#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Gameplay/Cameras/Behaviors/BFollowCameraBehavior.h"
#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"

/** The input context of the player, with the actions that a seat and its camera use too */
static constexpr FStringView PlayContext = "Play";

void BSeatBehavior::OnSetup()
{
    Sounds = GetWorld().FindSubsystem<SSoundPlayerSubsystem>();
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input != nullptr)
    {
        UseAction = Input->FindAction("Use");
    }
    for (const FEntity Child : GetEntity().GetChildren())
    {
        Camera = Child.FindBehavior<BFollowCameraBehavior>() != nullptr ? Child : Camera;
    }
}

void BSeatBehavior::OnUpdate(float /*DeltaTime*/)
{
    const FEntity Near = HasDriver() ? FEntity() : FindNearPlayer();
    const bool bMayEnter = Near.IsValid() && bWasNear;
    bWasNear = Near.IsValid();
    ShowHint(HasDriver() ? RideHint : Near.IsValid() ? EnterHint : FString());
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(EngineLoop, EngineSound, HasDriver());
    }
    if (Input == nullptr || !UseAction.IsValid())
    {
        return;
    }
    if (HasDriver())
    {
        // The Player Control of the driver turns the context off one step after the driver got in
        Input->ActivateContext(PlayContext);
    }
    if (!Input->WasActionPressed(UseAction))
    {
        return;
    }
    if (HasDriver() && !bLocked)
    {
        Leave();
    }
    else if (bMayEnter)
    {
        Enter(Near);
    }
}

void BSeatBehavior::OnDisable()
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

void BSeatBehavior::Enter(FEntity Player)
{
    if (HasDriver())
    {
        return;
    }
    Driver = Player;
    Driver.SetActive(false);
    UseCamera(true);
}

void BSeatBehavior::Leave()
{
    if (!HasDriver())
    {
        return;
    }
    const FTransform Place = GetEntity().ComputeWorldTransform();
    const FVector Left = Place.Rotation.GetYawOnly().RotateVector(FVector::Right()) * -ExitDistance;
    Driver.FindBehavior<BCharacterBehavior>()->Teleport(Place.Location + Left);
    Driver.SetActive(true);
    Driver = FEntity();
    UseCamera(false);
}

FEntity BSeatBehavior::FindNearPlayer() const
{
    const BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(GetWorld());
    if (Player == nullptr || Player->GetEntity().FindBehavior<BCharacterBehavior>() == nullptr)
    {
        return {};
    }
    const FVector Away = Player->GetEntity().ComputeWorldTransform().Location - GetEntity().ComputeWorldTransform().Location;
    return Away.Length() <= EnterDistance ? Player->GetEntity() : FEntity();
}

void BSeatBehavior::ShowHint(FStringView Text)
{
    SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>();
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

void BSeatBehavior::UseCamera(bool bUse) const
{
    const FEntity Last = GetWorld().FindViewCamera();
    if (!Camera.IsValid() || !Last.IsValid())
    {
        return;
    }
    const FTransform View = Last.ComputeWorldTransform();
    Camera.SetActive(bUse);
    const FEntity Next = bUse ? Camera : GetWorld().FindViewCamera();
    BFollowCameraBehavior* const Follow = Next.IsValid() ? Next.FindBehavior<BFollowCameraBehavior>() : nullptr;
    if (Follow == nullptr)
    {
        return;
    }
    if (bUse)
    {
        // It begins to follow in the next frame, so it shows this one from the same place
        Camera.SetWorldPlace(View.Location, View.Rotation);
        Follow->Follow(GetEntity());
    }
    const FRotator Facing = View.Rotation.ToRotator();
    Follow->Look(Facing.Yaw, Facing.Pitch);
}
