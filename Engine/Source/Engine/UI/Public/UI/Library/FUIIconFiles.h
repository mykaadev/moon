#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIIconFile.h"

// The icons of the program and of its modules
class FUIIconFiles final
{
public: // Functions
    FUIIconFiles() = delete;

    /** Every PNG file in the Resources/Icons folders; the build writes this list */
    [[nodiscard]] static TArrayView<const FUIIconFile> GetAll();
};
