#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SpriteEditor/Types/FSpriteEditorData.h"

// The library of the sprite editor: it cuts a texture into pieces and makes things of them
class LSpriteEditorLibrary final
{
public: // Functions
    LSpriteEditorLibrary() = delete;

    /** Reads the pieces from the asset file again */
    static void Read(FSpriteEditorData& Data, class MEditor& Editor);

    /** Writes the pieces into the asset file for undo; the text to show, or why it failed */
    [[nodiscard]] static TResult<FString> Save(FSpriteEditorData& Data, class MEditor& Editor);

    /** Cuts the picture by the grid or around its shapes; a piece in its old place keeps its name */
    [[nodiscard]] static TResult<FString> CutPicture(FSpriteEditorData& Data, class MEditor& Editor);

    /** Makes the cells that the grid would cut again, to show them */
    static void FindCells(FSpriteEditorData& Data, class MEditor& Editor);

    /** The piece that shows its fields, or null */
    [[nodiscard]] static FSpritePiece* FindChosen(FSpriteEditorData& Data);

    /** Chooses the piece at Index, or adds it to or takes it from the chosen ones with bAdd */
    static void Pick(FSpriteEditorData& Data, int32 Index, bool bAdd);

    /** Chooses every piece from the last chosen one to Index */
    static void PickTo(FSpriteEditorData& Data, int32 Index);

    /** The smallest piece at Pixel, by its place, or IndexNone */
    [[nodiscard]] static int32 FindAt(const FSpriteEditorData& Data, FVector2 Pixel);

    /** Deletes the chosen pieces */
    static void Delete(FSpriteEditorData& Data);

    /** Sets the pivot of every chosen piece */
    static void SetPivot(FSpriteEditorData& Data, FVector2 Pivot);

    /** Starts to draw a piece at Pixel, or to move or resize the chosen one */
    static void StartDrag(FSpriteEditorData& Data, class MEditor& Editor, ESpriteDrag Drag, FVector2 Pixel);

    /** Goes on with the drag to Pixel, on a picture of PictureSize */
    static void DragTo(FSpriteEditorData& Data, FVector2 Pixel, FVector2 PictureSize);

    /** Ends the drag; a box that is too small to be meant goes away */
    static void EndDrag(FSpriteEditorData& Data);

    /** The pieces as the rows of a table */
    [[nodiscard]] static TArray<struct FPropertyTableRow> GetRows(FSpriteEditorData& Data);

    /** Makes a flipbook of the chosen pieces beside the texture and opens it */
    [[nodiscard]] static TResult<FString> MakeFlipbook(const FSpriteEditorData& Data, class MEditor& Editor);

    /** Places a sprite of each chosen piece in the middle of the view */
    static void PlaceInScene(const FSpriteEditorData& Data, class MEditor& Editor);

private:
    /** The picture's pixels, read from its file the first time */
    [[nodiscard]] static TResult<void> ReadImage(FSpriteEditorData& Data, class MEditor& Editor);

    /** The texture's name, which new pieces are named after */
    [[nodiscard]] static FString GetName(const FSpriteEditorData& Data, class MEditor& Editor);

    /** The chosen pieces' places, in the order of the table */
    [[nodiscard]] static TArray<int32> GetOrder(const FSpriteEditorData& Data);

    /** Name without the number at its end, such as Hero_Run for Hero_Run_3 */
    [[nodiscard]] static FString DropNumber(FStringView Name);
};
