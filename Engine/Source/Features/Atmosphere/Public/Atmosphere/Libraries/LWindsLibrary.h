#pragma once

#include "Core/CoreMinimal.h"

// Asks a world for its wind, for behaviors that let it push smoke, sails or arrows
class LWindsLibrary final
{
public: // Functions
    /** How fast the air moves at Place in World, and which way, in centimeters per second; zero without a Wind. The meshes
     * there bend in the same gusts */
    [[nodiscard]] static FVector GetVelocity(class MWorld& World, const FVector& Place);
};
