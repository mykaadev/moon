#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Packing/Types/FPackKey.h"

// The key inside a finished game. MoonBuild writes it there when it makes the game to share. It keeps curious people out of the packed
// files, and does not stop someone who takes the program apart
class LProgramKeyLibrary final
{
public: // Functions
    LProgramKeyLibrary() = delete;

    /** The key in this program, or nothing */
    [[nodiscard]] static TOptional<FPackKey> Find();

private: // Variables
    /** What the bytes in the program differ by, so that the key is not there as it is. ProgramStamp.cs has the same */
    static constexpr uint8 Mask = 0xA7;

    /** The type and the number of the resource that holds it. ProgramStamp.cs has the same */
    static constexpr int32 ResourceType = 777;
    static constexpr int32 ResourceId = 1;
};
