#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Changes of the files of materials, each one step that undo takes back
class LMaterialFilesLibrary final
{
public: // Functions
    LMaterialFilesLibrary() = delete;

    /** Writes what Values changes of Base into the file of the material Id */
    [[nodiscard]] static TResult<void> Write(class MEditor& Editor, FAssetId Id, const struct FMaterial& Values, const FMaterial& Base);

    /** Gives the material Material a graph of its own beside it, which looks as the material did; the text to show */
    [[nodiscard]] static TResult<FString> MakeGraph(MEditor& Editor, FAssetId Material);
};
