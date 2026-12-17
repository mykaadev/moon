#include "Rocket/MRocket.h"

#include "Components/Data/Components.h"
#include "Input/MInput.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Physics3D/MPhysics3D.h"
#include "Round/MRound.h"
#include "Seats/MSeat.h"

/** The input context that is on while someone flies */
static constexpr FStringView FlyContext = "Fly";

/** Where space begins, in centimeters above the ground */
static constexpr float SpaceHeight = 10000000.0f;

/** How fast it slows down near a place, per second: with twice the way left it is twice as fast */
static constexpr float Approach = 0.8f;

/** The slowest it lands, in centimeters per second */
static constexpr float LandSpeed = 150.0f;

/** How high above the pad it flies home at least, in centimeters, and for each centimeter of way left */
static constexpr float HomeHeight = 6000.0f;
static constexpr float HomeClimb = 0.3f;

/** How near the middle of its pad it must be to land, in centimeters */
static constexpr float PadReach = 100.0f;

/** How far over and under its feet it looks for the ground, in centimeters */
static constexpr float FootRise = 50.0f;
static constexpr float FootReach = 6.0f;

void MRocket::OnSetup()
{
    Pad = GetWorld().ToUniverse(GetEntity().ComputeWorldTransform().Location);
    Figure = GetEntity().FindChild("Figure");
    Flame = GetEntity().FindChild("Flame");
    Seat = FindBehavior<MSeat>();
    Input = GetWorld().FindSubsystem<MInput>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("Move");
        RiseAction = Input->FindAction("Rise");
        SinkAction = Input->FindAction("Sink");
        HomeAction = Input->FindAction("FlyHome");
    }
}

void MRocket::OnUpdate(float DeltaTime)
{
    if (Input != nullptr && bFlown)
    {
        Input->ActivateContext(FlyContext);
        ReadInput();
    }
    UpdateLooks(DeltaTime);
    UpdateTexts();
}

void MRocket::OnFixedUpdate(float FixedDeltaTime)
{
    const bool bWasFlown = bFlown;
    bFlown = Seat != nullptr && Seat->HasDriver();
    bStanding = FindGround();
    if (!bFlown)
    {
        if (bWasFlown)
        {
            // The speed wakes the body, which may sleep after it hovered, so it falls the last bit
            FBody3DComponent& Body = GetEntity().EditComponent<FBody3DComponent>();
            Body.GravityScale = 1.0f;
            Body.Velocity = FVector::Up() * -LandSpeed;
            Fly(FVector::Zero(), 0.0f);
            bHoming = false;
            if (Input != nullptr)
            {
                Input->DeactivateContext(FlyContext);
            }
        }
        return;
    }
    Seat->SetLocked(!bStanding);

    const FVector Place = (GetWorld().ToUniverse(GetEntity().ComputeWorldTransform().Location) - Pad).ToVector();
    const float TopSpeed = GroundSpeed + SpeedPerHeight * FMath::Max(Place.Z, 0.0f);
    FVector Wanted = bHoming ? ComputeHomeVelocity(Place, TopSpeed) : ComputeAskedVelocity(Place, TopSpeed);
    if (bStanding && Wanted.Z <= 0.0f)
    {
        Wanted = FVector::Zero();
        bHoming = bHoming && FVector2(Place.X, Place.Y).Length() > PadReach;
    }
    FBody3DComponent& Body = GetEntity().EditComponent<FBody3DComponent>();
    const FVector Change = Wanted - Body.Velocity;
    Body.GravityScale = 0.0f;
    Body.Velocity += Change.GetSafeNormal() * FMath::Min(Change.Length(), TopSpeed * FixedDeltaTime);
}

void MRocket::OnDisable()
{
    if (Input != nullptr && bFlown)
    {
        Input->DeactivateContext(FlyContext);
    }
    if (MRound* const Round = GetWorld().FindSubsystem<MRound>())
    {
        Round->SetStatus("");
    }
}

void MRocket::Fly(const FVector& InSide, float InUp)
{
    Side = InSide.Length() > 1.0f ? InSide.GetSafeNormal() : InSide;
    Up = FMath::Clamp(InUp, -1.0f, 1.0f);
    bHoming = bHoming && Side.IsNearlyZero() && Up == 0.0f;
}

float MRocket::GetHeight() const
{
    return static_cast<float>(GetWorld().ToUniverse(GetEntity().ComputeWorldTransform().Location).Z - Pad.Z);
}

void MRocket::ReadInput()
{
    const auto GetHeld = [this](FInputActionId Action)
    {
        return Action.IsValid() && Input->IsActionActive(Action) ? 1.0f : 0.0f;
    };
    const FVector2 Asked = MoveAction.IsValid() ? Input->GetAxis2D(MoveAction) : FVector2();
    const MEntity Camera = GetWorld().FindViewCamera();
    const FQuat Heading = Camera.IsValid() ? Camera.ComputeWorldTransform().Rotation.GetYawOnly() : FQuat::Identity();
    if (HomeAction.IsValid() && Input->WasActionPressed(HomeAction))
    {
        FlyHome();
    }
    Fly(Heading.RotateVector(FVector(Asked.Y, Asked.X, 0.0f)), GetHeld(RiseAction) - GetHeld(SinkAction));
}

FVector MRocket::ComputeAskedVelocity(const FVector& Place, float TopSpeed) const
{
    // Slower near the top of the sky and near the sea, and no farther to the sides than its range
    const bool bTooFar = FVector2(Place.X, Place.Y).Length() > Range && FVector::DotProduct(Side, Place) > 0.0f;
    FVector Wanted = bTooFar ? FVector::Zero() : Side * TopSpeed;
    const float MostUp = FMath::Clamp((Range - Place.Z) * Approach, 0.0f, TopSpeed);
    const float MostDown = Place.Z <= -Depth ? 0.0f : FMath::Clamp((Place.Z + Depth) * Approach, LandSpeed, TopSpeed);
    Wanted.Z = Up > 0.0f ? Up * MostUp : Up * MostDown;
    return Wanted;
}

FVector MRocket::ComputeHomeVelocity(const FVector& Place, float TopSpeed) const
{
    // Far away it stays high, where it is fast; over the pad it goes straight down
    const FVector Way(-Place.X, -Place.Y, 0.0f);
    const float Distance = Way.Length();
    FVector Wanted = Way.GetSafeNormal() * FMath::Min(Distance * Approach, TopSpeed);
    const float Cruise = FMath::Max(HomeHeight, Distance * HomeClimb);
    Wanted.Z = Distance < PadReach ? -FMath::Clamp(Place.Z * Approach, LandSpeed, TopSpeed)
                                   : FMath::Clamp((Cruise - Place.Z) * Approach, -TopSpeed, TopSpeed);
    return Wanted;
}

bool MRocket::FindGround() const
{
    const MPhysics3D* const Physics = GetWorld().FindSubsystem<MPhysics3D>();
    const FVector Feet = GetEntity().ComputeWorldTransform().Location;
    const FVector Down = FVector::Up() * -1.0f;
    return Physics != nullptr && Physics->CastRay(Feet - Down * FootRise, Feet + Down * FootReach, GetEntity()).IsSet();
}

void MRocket::UpdateLooks(float DeltaTime)
{
    const float Caught = 1.0f - FMath::Exp(-4.0f * DeltaTime);
    const FVector Velocity = GetEntity().GetComponent<FBody3DComponent>().Velocity;
    if (Figure.IsValid())
    {
        const float TopSpeed = GroundSpeed + SpeedPerHeight * FMath::Max(GetHeight(), 0.0f);
        const FVector Along = bFlown ? FVector(Velocity.X, Velocity.Y, 0.0f) / TopSpeed : FVector::Zero();
        const FVector Axis = FVector::CrossProduct(FVector::Up(), Along).GetSafeNormal();
        const float Angle = FMath::DegreesToRadians(LeanAngle) * FMath::Min(Along.Length(), 1.0f);
        const FQuat Lean = Angle > 0.0f ? FQuat::FromAxisAngle(Axis, Angle) : FQuat::Identity();
        FQuat& Rotation = Figure.EditComponent<FTransformComponent>().Local.Rotation;
        Rotation = FQuat::Slerp(Rotation, Lean, Caught);
    }
    if (!Flame.IsValid())
    {
        return;
    }

    // It idles while it hovers, and burns long on the way up
    const bool bBurns = bFlown && (!bStanding || Up > 0.0f);
    const float Power = !bBurns ? 0.0f : Up > 0.0f || (bHoming && Velocity.Z > 0.0f) ? 1.0f : 0.45f;
    Burn += (Power - Burn) * Caught;
    BurnTime += DeltaTime;
    Flame.SetActive(Burn > 0.02f);
    if (Flame.IsActiveSelf())
    {
        const float Flicker = 1.0f + 0.08f * FMath::Sin(BurnTime * 47.0f) + 0.06f * FMath::Sin(BurnTime * 31.0f);
        FTransformComponent& Place = Flame.EditComponent<FTransformComponent>();
        Place.Local.Scale = FVector(0.5f + 0.5f * Burn, 0.5f + 0.5f * Burn, Burn * Flicker);
        Place.Local.Rotation = Figure.IsValid() ? Figure.GetComponent<FTransformComponent>().Local.Rotation : FQuat::Identity();
    }
}

void MRocket::UpdateTexts() const
{
    MRound* const Round = GetWorld().FindSubsystem<MRound>();
    if (Round == nullptr || Seat == nullptr)
    {
        return;
    }
    const float Meters = FMath::Max(GetHeight() / 100.0f, 0.0f);
    const float Speed = GetEntity().GetComponent<FBody3DComponent>().Velocity.Length() / 100.0f;
    Round->SetStatus(!bFlown ? FString()
            : Meters < 1000.0f ? FString::Format("HEIGHT {:.0f} m    SPEED {:.0f} m/s", Meters, Speed)
                               : FString::Format("HEIGHT {:.1f} km    SPEED {:.0f} m/s", Meters / 1000.0f, Speed));
    Seat->SetRideHint(bStanding ? "Hold Space to take off. Press E to get out."
            : bHoming           ? "It flies home by itself. Press any other key to take over."
            : Meters * 100.0f > SpaceHeight ? "You are in space! Press R to fly home."
                                            : "Space up, Left Shift down, W A S D to the sides, R to fly home.");
}
