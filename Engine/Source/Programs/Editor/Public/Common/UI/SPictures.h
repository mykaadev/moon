#pragma once

#include "CoreMinimal.h"

// What every view of a picture draws behind and around it
class SPictures final
{
public: // Functions
    SPictures() = delete;

    /** Draws a checker of two shades from Min to Max, so see-through parts of a picture show */
    static void DrawChecker(const class SUICanvas& Canvas, FVector2 Min, FVector2 Max);
};
