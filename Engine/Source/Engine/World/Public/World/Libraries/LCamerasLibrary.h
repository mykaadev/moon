#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"
#include "World/Views/Types/FWorldView.h"

// What the cameras of a world need, whatever draws it
class LCamerasLibrary final
{
public: // Functions
    LCamerasLibrary() = delete;

    /** The picture that Camera makes, wherever it is drawn */
    [[nodiscard]] static FWorldView GetView(FEntity Camera);
};
