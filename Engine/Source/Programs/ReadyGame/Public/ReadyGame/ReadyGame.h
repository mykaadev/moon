#pragma once

#include "Application/Objects/MGame.h"

/** Makes the game a project has until its C++ brings one with IMPLEMENT_GAME */
[[nodiscard]] TUniquePtr<MGame> CreateReadyGame();
