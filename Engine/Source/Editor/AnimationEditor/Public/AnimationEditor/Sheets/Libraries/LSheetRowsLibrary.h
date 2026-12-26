#pragma once

#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "AnimationEditor/Sheets/Types/FSheetData.h"
#include "Core/CoreMinimal.h"

// Turns the rows of a sheet into the sequences of an animation set
class LSheetRowsLibrary final
{
public: // Functions
    LSheetRowsLibrary() = delete;

    /** The rows of Sheet from the top. Pieces with names of their own, such as Hero_Walk_Up_0, name their row and say where it looks */
    [[nodiscard]] static TArray<FSheetRow> Find(const FSpriteSheet& Sheet);

    /** The order that Rows already have, or OneRow */
    [[nodiscard]] static ESheetOrder FindOrder(const TArray<FSheetRow>& Rows);

    /** Gives Rows the directions of Order, and all rows of an animation the name of its first */
    static void SetOrder(TArray<FSheetRow>& Rows, ESheetOrder Order);

    /** Names Rows after Text: a name and a direction for each row, such as "Walk Right, Walk Up, -". - leaves a row out */
    [[nodiscard]] static TResult<void> Read(TArray<FSheetRow>& Rows, FStringView Text);

    /** Puts the flipbooks of Rows into Set as its layer Layer; pictures at the same place are replaced */
    [[nodiscard]] static TResult<void> AddTo(FAnimationSet& Set, const TArray<FSheetRow>& Rows, FStringView Layer, bool bMirror);

    /** The name of the flipbook of Row, after Name, such as Hero_Walk_Up */
    [[nodiscard]] static FString MakeName(FStringView Name, const FSheetRow& Row);

    /** The angle of Direction in degrees from the right, counterclockwise */
    [[nodiscard]] static float GetAngle(ESheetDirection Direction);

private: // Types
    /** A picture with the angle that it looks to */
    struct FPlaced final
    {
        FSequencePicture Picture;
        float Angle = 0.0f;
    };

private: // Functions
    /** Name without the number at its end */
    [[nodiscard]] static FStringView DropNumber(FStringView Name);

    /** The directions of the rows of an animation in Order */
    [[nodiscard]] static TArray<ESheetDirection> GetDirections(ESheetOrder Order);

    /** Names Rows after the names of their pieces, without the words that all of them start with */
    static void NameRows(TArray<FSheetRow>& Rows);

    /** Adds the pictures of Pictures that look to a side again as the other side, where that has none */
    static void AddMirrored(TArray<FPlaced>& Pictures, FStringView Layer);

    /** Spreads the directions of Sequence so that each of Pictures has one, and puts them there */
    [[nodiscard]] static TResult<void> Place(FAnimationSequence& Sequence, const TArray<FPlaced>& Pictures);
};
