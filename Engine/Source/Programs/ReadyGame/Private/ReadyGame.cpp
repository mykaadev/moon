#include "ReadyGame.h"

#include "Application/MApplication.h"
#include "Characters/MCharacter.h"
#include "Characters/MPlayerControl.h"
#include "Input/MInput.h"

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
    const MPlayerControl* const Player = MPlayerControl::FindPlayer(Application.GetWorld());
    MCharacter* const Character = Player != nullptr ? Player->GetEntity().FindBehavior<MCharacter>() : nullptr;
    if (Character != nullptr && Application.GetPlayStart().IsSet())
    {
        Character->Teleport(Application.GetPlayStart().GetValue());
    }
}

void MReadyGame::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (Application.GetSubsystem<MInput>().WasKeyPressed(EKey::Escape))
    {
        Application.QuitGame();
    }
}

TUniquePtr<MGame> CreateReadyGame()
{
    return MakeUnique<MReadyGame>();
}
