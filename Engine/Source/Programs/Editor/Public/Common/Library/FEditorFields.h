#pragma once

#include "CoreMinimal.h"

// What every property grid of the editor needs to show assets: pictures, parts and Browse
class FEditorFields final
{
public: // Functions
    FEditorFields() = delete;

    /** The context of a grid in Editor, with everything about assets filled in */
    [[nodiscard]] static struct FPropertyGridContext MakeContext(class MEditor& Editor);

private:
    /** The part names of the mesh Mesh, read in the background; unset while reading */
    [[nodiscard]] static TOptional<TArray<FString>> GetMeshParts(class MAssetLoader& Loader, const struct FAssetId& Mesh);
};
