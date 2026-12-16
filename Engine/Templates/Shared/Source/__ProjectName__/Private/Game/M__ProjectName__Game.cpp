#include "Game/M{{ProjectName}}Game.h"

#include "Characters/MCharacter.h"
#include "Characters/MPlayerControl.h"
#include "Input/MInput.h"
#include "Rendering/MRenderer.h"

/** The log category of the game */
static constexpr FLogCategory Log{{ProjectName}}{"{{ProjectName}}"};

void M{{ProjectName}}Game::OnStart(MApplication& Application)
{
    Application.GetSubsystem<MRenderer>().SetClearColor(BackgroundColor);

    // Play from Here in the editor starts the player at the place that was clicked
    const MPlayerControl* const Player = MPlayerControl::FindPlayer(Application.GetWorld());
    if (Player != nullptr && Application.GetPlayStart().IsSet())
    {
        Player->GetEntity().FindBehavior<MCharacter>()->Teleport(Application.GetPlayStart().GetValue());
    }
    FLog::Info(Log{{ProjectName}}, "Started. Press Escape to quit.");
}

void M{{ProjectName}}Game::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (Application.GetSubsystem<MInput>().WasKeyPressed(EKey::Escape))
    {
        Application.RequestExit();
    }
}

IMPLEMENT_GAME(M{{ProjectName}}Game)
