#pragma once

#include "CoreMinimal.h"
#include "Meshes/Data/FDetailView.h"
#include "World/MEntity.h"

// What the cameras of a world need, whatever draws it
class FCameras final
{
public: // Functions
    FCameras() = delete;

    /** What Camera's picture, Height pixels high, does not show: errors of up to Pixels pixels */
    [[nodiscard]] static FDetailView GetDetailView(MEntity Camera, float Pixels, float Height = LargePicture);

public: // Variables
    /** The height of a large picture, for work that must suit whatever the picture's size is */
    static constexpr float LargePicture = 2160.0f;
};
