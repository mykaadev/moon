#pragma once

#include "Core/Containers/Types/TArrayView.h"

// Numbers from the operating system that nobody can guess, for secrets. For anything else FRandomStream is faster
class LRandomBytesLibrary final
{
public: // Functions
    LRandomBytesLibrary() = delete;

    /** Fills Out; false when the operating system gives none */
    [[nodiscard]] static bool Fill(TArrayView<uint8> Out);
};
