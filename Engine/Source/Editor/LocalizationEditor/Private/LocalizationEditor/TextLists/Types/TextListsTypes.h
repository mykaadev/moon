#pragma once

#include "Core/CoreMinimal.h"

// Which texts of a language a list shows
enum class ETextFilter : uint8
{
    All,
    Missing,
    Changed,
    Wrong,
    Unused, // The translations that nothing in the project uses
};
