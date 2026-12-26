#include "ReadyGame/ReadyGame.h"

#include "Application/Objects/MApplication.h"
#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Input/Subsystems/SInputSubsystem.h"

// The game of a project without C++
class MReadyGame final : public MGame
{
public: // Functions
    //~ Begin MApplicationClient
    void OnStart(MApplication& Application) override;

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override;
    //~ End MApplicationClient
};

void MReadyGame::OnStart(MApplication& Application)
{
    // Play from Here in the editor starts the player at the place that was clicked
    const BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(Application.GetWorld());
    BCharacterBehavior* const Character = Player != nullptr ? Player->GetEntity().FindBehavior<BCharacterBehavior>() : nullptr;
    if (Character != nullptr && Application.GetPlayStart().IsSet())
    {
        Character->Teleport(Application.GetPlayStart().GetValue());
    }
}

void MReadyGame::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (Application.GetSubsystem<SInputSubsystem>().WasKeyPressed(EKey::Escape))
    {
        Application.QuitGame();
    }
}

TUniquePtr<MGame> CreateReadyGame()
{
    return MakeUnique<MReadyGame>();
}
