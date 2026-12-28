#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"

// Reads material graphs, and makes their shaders in advance for a game, which has no shader compiler
class LMaterialCookLibrary final
{
public: // Constants
    /** What the files of these shaders end with */
    static constexpr FStringView Extension = "shader";

public: // Functions
    LMaterialCookLibrary() = delete;

    /** The graph Id of Assets as code; an error when it cannot be drawn */
    [[nodiscard]] static TResult<FMaterialCode> ReadGraph(const class MAssetRegistry& Assets, struct FAssetId Id);

    /** A hash of Text, the code of a graph, for the shaders of games. It is another one for an engine that shades in another way */
    [[nodiscard]] static uint64 GetGameKey(FStringView Text);

    /** The file in Directory that has the shader of the graph Entry of Assets for a game */
    [[nodiscard]] static TResult<FString> GetFile(const class MAssetRegistry& Assets, const struct FAssetEntry& Entry, FStringView Directory);

    /** Makes that file. It waits for the shader compiler, which takes seconds */
    [[nodiscard]] static TResult<void> Cook(const class MAssetRegistry& Assets, const struct FAssetEntry& Entry, FStringView Directory);

    /** Keeps Spirv in the file Path */
    [[nodiscard]] static TResult<void> Save(FStringView Path, TArrayView<const uint32> Spirv);
};
