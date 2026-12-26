#pragma once

#include "Application/Objects/MApplicationClient.h"
#include "Core/CoreMinimal.h"

// The base class of the main class of a game project
class MGame : public MApplicationClient
{
};

/** Creates the game. A project implements it at most once, with IMPLEMENT_GAME; without it, the engine's ready-made game runs */
TUniquePtr<MGame> CreateGame();

// Declares GameClass as the project's game; put it in one .cpp file of the project
#define IMPLEMENT_GAME(GameClass) \
    TUniquePtr<MGame> CreateGame() { return MakeUnique<GameClass>(); }
