#pragma once

#include "Core/CoreMinimal.h"

/** A function that creates the game of a project */
using FCreateGameFunction = TUniquePtr<class MGame> (*)();
