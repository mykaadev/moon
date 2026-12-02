#include "Game/M{{ProjectName}}Game.h"

static constexpr FLogCategory Log{{ProjectName}}{"{{ProjectName}}"};

void M{{ProjectName}}Game::OnStart(MApplication& Application)
{
    Application.GetRenderer().SetClearColor(BackgroundColor);
    FLog::Info(Log{{ProjectName}}, "Started. Press Escape to quit.");
}

void M{{ProjectName}}Game::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (Application.GetInput().WasKeyPressed(EKey::Escape))
    {
        Application.RequestExit();
    }
}

IMPLEMENT_GAME(M{{ProjectName}}Game)
