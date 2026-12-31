#pragma once

#include "Core/CoreMinimal.h"
#include "Gameplay/Types/FGameplayActions.h"
#include "Input/Types/InputTypes.h"
#include "World/Behaviors/BBehavior.h"

// Lets the player drive the Character on the same entity
class BPlayerControlBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnSetup() override;
    void OnEnable() override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End BBehavior

    /** The first Player Control of World that is on, or null */
    [[nodiscard]] static BPlayerControlBehavior* FindPlayer(class MWorld& World);

    /** Moves the Character of that one to Place, when it is set: a game gives MApplication::GetPlayStart, for Play from Here */
    static void StartPlayer(class MWorld& World, const TOptional<FVector>& Place);

private: // Functions
    /** The first Player Control of World that is on and is not Ignored, or null */
    [[nodiscard]] static BPlayerControlBehavior* FindRunning(class MWorld& World, const BPlayerControlBehavior* Ignored);

private: // Variables
    /** The input context that holds the actions; it is on while the player is in control */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Context"), Suggestions("InputContexts"))
    FString ContextName = FString(FGameplayActions::Play);

    /** The input action that walks: X to the right and Y forward */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Move Action"), Suggestions("InputActions"))
    FString MoveName = FString(FGameplayActions::Move);

    /** The input action to hold to run */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Run Action"), Suggestions("InputActions"))
    FString RunName = FString(FGameplayActions::Run);

    /** The input action that jumps */
    MPROPERTY(EditAnywhere, Advanced, Category("Input"), DisplayName("Jump Action"), Suggestions("InputActions"))
    FString JumpName = FString(FGameplayActions::Jump);

    /** The player's input, owned by the session; null in a world without it */
    class SInputSubsystem* Input = nullptr;

    /** The character it drives, on the same entity */
    class BCharacterBehavior* Character = nullptr;

    /** Walks */
    FInputActionId MoveAction;

    /** Held to run */
    FInputActionId RunAction;

    /** Jumps */
    FInputActionId JumpAction;
};