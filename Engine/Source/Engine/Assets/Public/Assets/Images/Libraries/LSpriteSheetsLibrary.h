#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Assets/Images/Types/FSpriteGrid.h"
#include "Assets/Images/Types/FSpriteSheet.h"
#include "Core/CoreMinimal.h"

// Cuts a picture into pieces: by a grid, or around each thing that is drawn on it
class LSpriteSheetsLibrary final
{
public: // Functions
    LSpriteSheetsLibrary() = delete;

    /** The whole cells of Grid that fit on Image, row by row, without names */
    [[nodiscard]] static TArray<FSpritePiece> CutGrid(const FImage& Image, const FSpriteGrid& Grid);

    /** A box around each thing drawn on Image, row by row, without names */
    [[nodiscard]] static TArray<FSpritePiece> CutShapes(const FImage& Image);

    /** Names Pieces after Base; one in the place of an old piece keeps its name and pivot */
    static void KeepNames(TArray<FSpritePiece>& Pieces, const TArray<FSpritePiece>& Old, FStringView Base);

    /** Base, or Base with the first free number when a piece has it; Except is not looked at */
    [[nodiscard]] static FString MakeName(const TArray<FSpritePiece>& Pieces, FStringView Base, int32 Except = IndexNone);

private:
    /** True when a pixel of Image in Piece can be seen */
    [[nodiscard]] static bool HasPixels(const FImage& Image, const FSpritePiece& Piece);

    /** The box around the pixels that touch the one at Start; marks them in Seen */
    [[nodiscard]] static FSpritePiece TakeShape(const FImage& Image, int32 Start, TArray<uint8>& Seen, TArray<int32>& Waiting);

    /** Joins the boxes that overlap, such as a hat that floats over a head */
    static void JoinOverlaps(TArray<FSpritePiece>& Pieces);

    /** Sorts boxes as people read: the rows from the top, each from the left */
    static void SortByRows(TArray<FSpritePiece>& Pieces);
};
