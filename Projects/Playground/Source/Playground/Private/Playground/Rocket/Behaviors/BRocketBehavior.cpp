#include "Playground/Rocket/Behaviors/BRocketBehavior.h"

#include "Input/Subsystems/SInputSubsystem.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"
#include "Playground/Seats/Behaviors/BSeatBehavior.h"
#include "World/Components/CTransformComponent.h"

/** The input context that is on while someone flies */
static constexpr FStringView FlyContext = "Fly";

/** Where space begins, in centimeters above the ground */
static constexpr float SpaceHeight = 10000000.0f;

/** How fast it slows down near a place, per second: with twice the way left it is twice as fast */
static constexpr float Approach = 0.8f;

/** The slowest it lands, in centimeters per second */
static constexpr float LandSpeed = 150.0f;

/** How high above the pad it flies home at least, in centimeters */
static constexpr float HomeHeight = 6000.0f;
static constexpr float HomeClimb = 0.3f;

/** How near the middle of its pad it must be to land, in centimeters */
static constexpr float PadReach = 100.0f;

/** How far over and under its feet it looks for the ground, in centimeters */
static constexpr float FootRise = 50.0f;
static constexpr float FootReach = 6.0f;

void BRocketBehavior::OnSetup()
{
    Pad = GetWorld().ToUniverse(GetEntity().ComputeWorldTransform().Location);
    Figure = GetEntity().FindChild("Figure");
    Flame = GetEntity().FindChild("Flame");
    Seat = FindBehavior<BSeatBehavior>();
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input != nullptr)
    {
        MoveAction = Input->FindAction("Move");
        RiseAction = Input->FindAction("Rise");
        SinkAction = Input->FindAction("Sink");
        HomeAction = Input->FindAction("FlyHome");
    }
}

void BRocketBehavior::OnUpdate(float DeltaTime)
{
    if (Input != nullptr && bFlown)
    {
        Input->ActivateContext(FlyContext);
        ReadInput();
    }
    UpdateLooks(DeltaTime);
    UpdateTexts();
}

void BRocketBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    const bool bWasFlown = bFlown;
    bFlown = Seat != nullptr && Seat->HasDriver();
    bStanding = FindGround();
    if (!bFlown)
    {
        if (bWasFlown)
        {
            // The speed wakes the body, which may sleep after it hovered, so it falls the last bit
            CBody3DComponent& Body = GetEntity().EditComponent<CBody3DComponent>();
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
    const float TopSpeed = GroundSpeed + SpeedPerHeight * LMathLibrary::Max(Place.Z, 0.0f);
    FVector Wanted = bHoming ? ComputeHomeVelocity(Place, TopSpeed) : ComputeAskedVelocity(Place, TopSpeed);
    if (bStanding && Wanted.Z <= 0.0f)
    {
        Wanted = FVector::Zero();
        bHoming = bHoming && FVector2(Place.X, Place.Y).Length() > PadReach;
    }
    CBody3DComponent& Body = GetEntity().EditComponent<CBody3DComponent>();
    const FVector Change = Wanted - Body.Velocity;
    Body.GravityScale = 0.0f;
    Body.Velocity += Change.GetSafeNormal() * LMathLibrary::Min(Change.Length(), TopSpeed * FixedDeltaTime);
}

void BRocketBehavior::OnDisable()
{
    if (Input != nullptr && bFlown)
    {
        Input->DeactivateContext(FlyContext);
    }
    if (SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>())
    {
        Round->SetStatus("");
    }
}

void BRocketBehavior::Fly(const FVector& InSide, float InUp)
{
    Side = InSide.Length() > 1.0f ? InSide.GetSafeNormal() : InSide;
    Up = LMathLibrary::Clamp(InUp, -1.0f, 1.0f);
    bHoming = bHoming && Side.IsNearlyZero() && Up == 0.0f;
}

float BRocketBehavior::GetHeight() const
{
    return static_cast<float>(GetWorld().ToUniverse(GetEntity().ComputeWorldTransform().Location).Z - Pad.Z);
}

void BRocketBehavior::ReadInput()
{
    const auto GetHeld = [this](FInputActionId Action)
    {
        return Action.IsValid() && Input->IsActionActive(Action) ? 1.0f : 0.0f;
    };
    const FVector2 Asked = MoveAction.IsValid() ? Input->GetAxis2D(MoveAction) : FVector2();
    const FEntity Camera = GetWorld().FindViewCamera();
    const FQuat Heading = Camera.IsValid() ? Camera.ComputeWorldTransform().Rotation.GetYawOnly() : FQuat::Identity();
    if (HomeAction.IsValid() && Input->WasActionPressed(HomeAction))
    {
        FlyHome();
    }
    Fly(Heading.RotateVector(FVector(Asked.Y, Asked.X, 0.0f)), GetHeld(RiseAction) - GetHeld(SinkAction));
}

FVector BRocketBehavior::ComputeAskedVelocity(const FVector& Place, float TopSpeed) const
{
    // Slower near the top of the sky and near the sea, and no farther to the sides than its range
    const bool bTooFar = FVector2(Place.X, Place.Y).Length() > Range && FVector::DotProduct(Side, Place) > 0.0f;
    FVector Wanted = bTooFar ? FVector::Zero() : Side * TopSpeed;
    const float MostUp = LMathLibrary::Clamp((Range - Place.Z) * Approach, 0.0f, TopSpeed);
    const float MostDown = Place.Z <= -Depth ? 0.0f : LMathLibrary::Clamp((Place.Z + Depth) * Approach, LandSpeed, TopSpeed);
    Wanted.Z = Up > 0.0f ? Up * MostUp : Up * MostDown;
    return Wanted;
}

FVector BRocketBehavior::ComputeHomeVelocity(const FVector& Place, float TopSpeed) const
{
    // Far away it stays high, where it is fast; over the pad it goes straight down
    const FVector Way(-Place.X, -Place.Y, 0.0f);
    const float Distance = Way.Length();
    FVector Wanted = Way.GetSafeNormal() * LMathLibrary::Min(Distance * Approach, TopSpeed);
    const float Cruise = LMathLibrary::Max(HomeHeight, Distance * HomeClimb);
    Wanted.Z = Distance < PadReach ? -LMathLibrary::Clamp(Place.Z * Approach, LandSpeed, TopSpeed)
                                   : LMathLibrary::Clamp((Cruise - Place.Z) * Approach, -TopSpeed, TopSpeed);
    return Wanted;
}

bool BRocketBehavior::FindGround() const
{
    const SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
    const FVector Feet = GetEntity().ComputeWorldTransform().Location;
    const FVector Down = FVector::Up() * -1.0f;
    return Physics != nullptr && Physics->CastRay(Feet - Down * FootRise, Feet + Down * FootReach, GetEntity()).IsSet();
}

void BRocketBehavior::UpdateLooks(float DeltaTime)
{
    const float Caught = 1.0f - LMathLibrary::Exp(-4.0f * DeltaTime);
    const FVector Velocity = GetEntity().GetComponent<CBody3DComponent>().Velocity;
    if (Figure.IsValid())
    {
        const float TopSpeed = GroundSpeed + SpeedPerHeight * LMathLibrary::Max(GetHeight(), 0.0f);
        const FVector Along = bFlown ? FVector(Velocity.X, Velocity.Y, 0.0f) / TopSpeed : FVector::Zero();
        const FVector Axis = FVector::CrossProduct(FVector::Up(), Along).GetSafeNormal();
        const float Angle = LMathLibrary::DegreesToRadians(LeanAngle) * LMathLibrary::Min(Along.Length(), 1.0f);
        const FQuat Lean = Angle > 0.0f ? FQuat::FromAxisAngle(Axis, Angle) : FQuat::Identity();
        FQuat& Rotation = Figure.EditComponent<CTransformComponent>().Local.Rotation;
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
        const float Flicker = 1.0f + 0.08f * LMathLibrary::Sin(BurnTime * 47.0f) + 0.06f * LMathLibrary::Sin(BurnTime * 31.0f);
        CTransformComponent& Place = Flame.EditComponent<CTransformComponent>();
        Place.Local.Scale = FVector(0.5f + 0.5f * Burn, 0.5f + 0.5f * Burn, Burn * Flicker);
        Place.Local.Rotation = Figure.IsValid() ? Figure.GetComponent<CTransformComponent>().Local.Rotation : FQuat::Identity();
    }
}

void BRocketBehavior::UpdateTexts() const
{
    SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>();
    if (Round == nullptr || Seat == nullptr)
    {
        return;
    }
    const float Meters = LMathLibrary::Max(GetHeight() / 100.0f, 0.0f);
    const float Speed = GetEntity().GetComponent<CBody3DComponent>().Velocity.Length() / 100.0f;
    Round->SetStatus(!bFlown ? FString()
            : Meters < 1000.0f ? FString::Format("HEIGHT {:.0f} m    SPEED {:.0f} m/s", Meters, Speed)
                               : FString::Format("HEIGHT {:.1f} km    SPEED {:.0f} m/s", Meters / 1000.0f, Speed));
    Seat->SetRideHint(bStanding ? "Hold Space to take off. Press E to get out."
            : bHoming           ? "It flies home by itself. Press any other key to take over."
            : Meters * 100.0f > SpaceHeight ? "You are in space! Press R to fly home."
                                            : "Space up, Left Shift down, W A S D to the sides, R to fly home.");
}
