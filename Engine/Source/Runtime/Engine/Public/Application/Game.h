#pragma once

#include "Application/ApplicationClient.h"
#include "CoreMinimal.h"

// The base class of the main class of a game project
class MGame : public MApplicationClient
{
};

/** Creates the game. Each game project implements it exactly once, with IMPLEMENT_GAME */
TUniquePtr<MGame> CreateGame();

// Declares GameClass as the game of the project. Put it in one .cpp file of the project:
//
//     IMPLEMENT_GAME(MSandboxGame)
#define IMPLEMENT_GAME(GameClass) \
    TUniquePtr<MGame> CreateGame() { return MakeUnique<GameClass>(); }
