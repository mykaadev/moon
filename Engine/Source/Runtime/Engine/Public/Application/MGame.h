#pragma once

#include "Application/MApplicationClient.h"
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
//
// The game's components, behaviors and subsystems are registered by its module's startup
// class, in the module's Private/M<Module>Module.cpp
#define IMPLEMENT_GAME(GameClass) \
    TUniquePtr<MGame> CreateGame() { return MakeUnique<GameClass>(); }
