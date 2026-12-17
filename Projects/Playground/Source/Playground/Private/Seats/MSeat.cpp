#include "Seats/MSeat.h"

#include "Audio/MSoundPlayer.h"
#include "Cameras/MFollowCamera.h"
#include "Characters/MCharacter.h"
#include "Characters/MPlayerControl.h"
#include "Input/MInput.h"
#include "Round/MRound.h"

/** The input context of the player, with the actions that a seat and its camera use too */
static constexpr FStringView PlayContext = "Play";

void MSeat::OnSetup()
{
    Sounds = GetWorld().FindSubsystem<MSoundPlayer>();
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        UseAction = Input->FindAction("Use");
    }
    for (const MEntity Child : GetEntity().GetChildren())
    {
        Camera = Child.FindBehavior<MFollowCamera>() != nullptr ? Child : Camera;
    }
}

void MSeat::OnUpdate(float /*DeltaTime*/)
{
    const MEntity Near = HasDriver() ? MEntity() : FindNearPlayer();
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

void MSeat::OnDisable()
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

void MSeat::Enter(MEntity Player)
{
    if (HasDriver())
    {
        return;
    }
    Driver = Player;
    Driver.SetActive(false);
    UseCamera(true);
}

void MSeat::Leave()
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
    UseCamera(false);
}

MEntity MSeat::FindNearPlayer() const
{
    const MPlayerControl* const Player = MPlayerControl::FindPlayer(GetWorld());
    if (Player == nullptr || Player->GetEntity().FindBehavior<MCharacter>() == nullptr)
    {
        return {};
    }
    const FVector Away = Player->GetEntity().ComputeWorldTransform().Location - GetEntity().ComputeWorldTransform().Location;
    return Away.Length() <= EnterDistance ? Player->GetEntity() : MEntity();
}

void MSeat::ShowHint(FStringView Text)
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

void MSeat::UseCamera(bool bUse) const
{
    const MEntity Last = GetWorld().FindViewCamera();
    if (!Camera.IsValid() || !Last.IsValid())
    {
        return;
    }
    const FTransform View = Last.ComputeWorldTransform();
    Camera.SetActive(bUse);
    const MEntity Next = bUse ? Camera : GetWorld().FindViewCamera();
    MFollowCamera* const Follow = Next.IsValid() ? Next.FindBehavior<MFollowCamera>() : nullptr;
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
