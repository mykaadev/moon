#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"

// Asks a world for its wind, for behaviors that let it push smoke, sails or arrows
class LWindsLibrary final
{
public: // Functions
    /** How fast the air moves at Place in World, and which way, in centimeters per second; zero without a Wind. The meshes
     * there bend in the same gusts */
    [[nodiscard]] static FVector GetVelocity(class MWorld& World, const FVector& Place);

    /** The wind of World now, to ask for many places with the function below; unset without one */
    [[nodiscard]] static TOptional<FRenderWind> Find(class MWorld& World);

    /** How fast the air moves at Place in Wind, which Find gave */
    [[nodiscard]] static FVector GetVelocity(const TOptional<FRenderWind>& Wind, const FVector& Place);
};
