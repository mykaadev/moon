#pragma once

#include "Application/MGame.h"

/**
 * Makes the game that a project has until its C++ brings one of its own with IMPLEMENT_GAME. It plays
 * the scene as it is, starts the player where Play from Here was clicked, and quits on Escape
 */
[[nodiscard]] TUniquePtr<MGame> CreateReadyGame();
