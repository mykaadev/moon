#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDrawSceneValue.h"

// Gives each scene value that a material reads a place on the GPU. The place of a name is the same in all scenes and never changes,
// so a material knows where to read, whatever scene it shows in
class MSceneValuePlaces final
{
public: // Functions
    /** The place of the value Name */
    [[nodiscard]] int32 FindOrAdd(FStringView Name);

    /** What Values gives each place. Values that no material reads are left out */
    [[nodiscard]] TArray<FDrawSceneValue> Arrange(TArrayView<const struct FSceneValue> Values) const;

private: // Variables
    /** The places by name */
    TMap<FString, int32> Places;
};
