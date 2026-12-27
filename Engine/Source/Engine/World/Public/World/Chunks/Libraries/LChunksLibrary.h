#pragma once

#include "Core/CoreMinimal.h"

// The parts of a game that players can have or not
class LChunksLibrary final
{
public: // Functions
    LChunksLibrary() = delete;

    /** What the packed file of all that is in no chunk is called */
    static constexpr FStringView BaseName = "Base";

    /** The folder beside a game with its packed files, and what their names end with */
    static constexpr FStringView PacksFolder = "Packs";
    static constexpr FStringView PackExtension = "pack";

    /** True when the player has the chunk Name, whatever its capitals. In the editor, where nothing is packed, all are there */
    [[nodiscard]] static bool Has(FStringView Name);

    /** Mounts the packed files of the game in ProjectDirectory, the base game first. An error when the base game cannot be read;
     * a chunk that cannot is left out and the log says why */
    static TResult<void> MountAll(FStringView ProjectDirectory);
};
