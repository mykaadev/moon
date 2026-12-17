#pragma once

#include "CoreMinimal.h"

// What every property grid of the editor needs to show assets: pictures, parts and Browse
class FEditorFields final
{
public: // Functions
    FEditorFields() = delete;

    /** The context of a grid in Editor, with everything about assets filled in */
    [[nodiscard]] static struct FPropertyGridContext MakeContext(class MEditor& Editor);

    /** The names of the pieces that Texture is cut into */
    [[nodiscard]] static TArray<FString> GetPieceNames(class MSpriteSheets& Sheets, const struct FAssetId& Texture);

private:
    /** The pieces that a sprite's Piece picks from; unset for other rows */
    [[nodiscard]] static TOptional<TArray<FString>> GetSpritePieces(class MSpriteSheets& Sheets, const struct FPropertyRowView& Row);

    /** The part names of the mesh Mesh, read in the background; unset while reading */
    [[nodiscard]] static TOptional<TArray<FString>> GetMeshParts(class MAssetLoader& Loader, const struct FAssetId& Mesh);
};
