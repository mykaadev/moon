#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIIconFile.h"

// The icons of the program and of its modules
class LUIIconFilesLibrary final
{
public: // Functions
    LUIIconFilesLibrary() = delete;

    /** Every PNG file in the Resources/Icons folders; the build writes this list */
    [[nodiscard]] static TArrayView<const FUIIconFile> GetAll();
};
