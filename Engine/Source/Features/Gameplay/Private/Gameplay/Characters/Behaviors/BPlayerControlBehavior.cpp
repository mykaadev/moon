#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"

#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "World/Objects/MWorld.h"

/** The log category of player controls */
static constexpr FLogCategory LogPlayerControl = FLogCategory("PlayerControl");

void BPlayerControlBehavior::OnSetup()
{
    Character = FindBehavior<BCharacterBehavior>();
    if (Character == nullptr)
    {
        LLogLibrary::Warning(LogPlayerControl, "The Player Control on '{}' has nothing to drive. Add a Character to the same entity.",
            GetEntity().GetName());
    }
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    if (Input == nullptr)
    {
        return;
    }
    MoveAction = Input->FindAction(MoveName);
    RunAction = Input->FindAction(RunName);
    JumpAction = Input->FindAction(JumpName);
    if (!MoveAction.IsValid())
    {
        LLogLibrary::Warning(LogPlayerControl,
            "The player cannot walk '{}': the project's input actions have no '{}'. Choose an input file that has it in "
            "Edit > Settings > Scenes & Startup.",
            GetEntity().GetName(), MoveName);
    }
}

void BPlayerControlBehavior::OnEnable()
{
    if (Input != nullptr)
    {
        Input->ActivateContext(ContextName);
    }
}

void BPlayerControlBehavior::OnDisable()
{
    if (Character != nullptr)
    {
        Character->Move(FVector::Zero());
        Character->SetRunning(false);
    }

    // Another one that took over keeps the actions on, whichever of the two hears of it first
    const BPlayerControlBehavior* const Other = Input != nullptr ? FindRunning(GetWorld(), this) : nullptr;
    if (Input != nullptr && (Other == nullptr || Other->ContextName != ContextName))
    {
        Input->DeactivateContext(ContextName);
    }
}

void BPlayerControlBehavior::OnUpdate(float)
{
    if (Input == nullptr || Character == nullptr || !MoveAction.IsValid())
    {
        return;
    }

    // Forward is where the camera looks, along the ground
    const FEntity Camera = GetWorld().FindViewCamera();
    const FQuat Heading =
        Camera.IsValid() ? Camera.ComputeWorldTransform().Rotation.GetYawOnly() : FQuat::Identity();
    const FVector2 Asked = Input->GetAxis2D(MoveAction);
    Character->Move(Heading.RotateVector(FVector::Forward()) * Asked.Y + Heading.RotateVector(FVector::Right()) * Asked.X);
    Character->SetRunning(RunAction.IsValid() && Input->IsActionActive(RunAction));
    if (JumpAction.IsValid() && Input->WasActionPressed(JumpAction))
    {
        Character->Jump();
    }
}

BPlayerControlBehavior* BPlayerControlBehavior::FindPlayer(MWorld& World)
{
    return FindRunning(World, nullptr);
}

void BPlayerControlBehavior::StartPlayer(MWorld& World, const TOptional<FVector>& Place)
{
    const BPlayerControlBehavior* const Player = Place.IsSet() ? FindPlayer(World) : nullptr;
    if (BCharacterBehavior* const Character = Player != nullptr ? Player->GetEntity().FindBehavior<BCharacterBehavior>() : nullptr)
    {
        Character->Teleport(Place.GetValue());
    }
}

BPlayerControlBehavior* BPlayerControlBehavior::FindRunning(MWorld& World, const BPlayerControlBehavior* Ignored)
{
    BPlayerControlBehavior* Found = nullptr;
    World.Each<CBehaviorListComponent>([&Found, Ignored](FEntity Entity, const CBehaviorListComponent&)
    {
        BPlayerControlBehavior* const Control = Found == nullptr && Entity.IsActive() ? Entity.FindBehavior<BPlayerControlBehavior>() : nullptr;
        if (Control != nullptr && Control != Ignored && Control->IsEnabled())
        {
            Found = Control;
        }
    });
    return Found;
}