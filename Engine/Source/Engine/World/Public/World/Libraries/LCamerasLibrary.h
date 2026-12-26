#pragma once

#include "Assets/Meshes/Types/FDetailView.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What the cameras of a world need, whatever draws it
class LCamerasLibrary final
{
public: // Functions
    LCamerasLibrary() = delete;

    /** What Camera's picture, Height pixels high, does not show: errors of up to Pixels pixels */
    [[nodiscard]] static FDetailView GetDetailView(FEntity Camera, float Pixels, float Height = LargePicture);

public: // Variables
    /** The height of a large picture, for work that must suit whatever the picture's size is */
    static constexpr float LargePicture = 2160.0f;
};
