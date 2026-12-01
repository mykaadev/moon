#pragma once

#include "Application/MApplicationClient.h"
#include "CoreMinimal.h"
#include "Application/Library/FGameComponents.h"

class MComponentRegistry;

// The base class of the main class of a game project
class MGame : public MApplicationClient
{
};

/** Creates the game. Each game project implements it exactly once, with IMPLEMENT_GAME */
TUniquePtr<MGame> CreateGame();

/** Registers the game's components: GameClass::RegisterComponents, when the game has one. IMPLEMENT_GAME implements it */
void RegisterGameComponents(MComponentRegistry& Types);

// Declares GameClass as the game of the project. Put it in one .cpp file of the project:
//
//     IMPLEMENT_GAME(MSandboxGame)
//
// A game whose components tools show, edit and save gives the class a static function that
// registers them. It runs before the startup level loads, and in the editor before any Play:
//
//     static void RegisterComponents(MComponentRegistry& Types) { Types.Register<FShipComponent>(); }
#define IMPLEMENT_GAME(GameClass)                                      \
    TUniquePtr<MGame> CreateGame() { return MakeUnique<GameClass>(); } \
    void RegisterGameComponents(MComponentRegistry& Types) { FGameComponents::Register<GameClass>(Types); }
