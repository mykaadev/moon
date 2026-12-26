#pragma once

#include "Core/CoreMinimal.h"

// In which order a flipbook shows its frames
enum class EFlipbookPlay : uint8
{
    Forward,
    Reverse,
    PingPong, // Forward, then back
};
