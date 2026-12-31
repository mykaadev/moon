#include "Tiles/Libraries/LTileTextLibrary.h"

/** The most cells that a run counts, so that a broken number does no harm */
static constexpr int32 LongestRun = 1 << 20;

FString LTileTextLibrary::Write(TArrayView<const FTile> Cells)
{
    int32 End = Cells.Num();
    while (End > 0 && Cells[End - 1].IsEmpty())
    {
        --End;
    }
    FString Text;
    for (int32 First = 0; First < End;)
    {
        const FTile Tile = Cells[First];
        int32 Next = First + 1;
        while (Next < End && Cells[Next] == Tile)
        {
            ++Next;
        }
        if (!Text.IsEmpty())
        {
            Text += ' ';
        }
        if (Next - First > 1)
        {
            Text += FString::Format("{}*", Next - First);
        }
        Text += FString::Format("{}", Tile.GetNumber());
        if (Tile.IsMirrored())
        {
            Text += 'x';
        }
        if (Tile.IsUpsideDown())
        {
            Text += 'y';
        }
        if (Tile.IsTurned())
        {
            Text += 't';
        }
        First = Next;
    }
    return Text;
}

template <typename FoundType>
void LTileTextLibrary::EachRun(FStringView Text, const FoundType& Found)
{
    int32 Place = 0;
    const auto ReadNumber = [&Text, &Place]()
    {
        int32 Number = 0;
        while (Place < Text.Len() && Text[Place] >= '0' && Text[Place] <= '9')
        {
            Number = LMathLibrary::Min(Number * 10 + (Text[Place] - '0'), LongestRun);
            ++Place;
        }
        return Number;
    };
    while (Place < Text.Len())
    {
        if (Text[Place] == ' ')
        {
            ++Place;
            continue;
        }
        int32 Count = 1;
        int32 Number = ReadNumber();
        if (Place < Text.Len() && Text[Place] == '*')
        {
            ++Place;
            Count = Number;
            Number = ReadNumber();
        }
        bool bMirrored = false;
        bool bUpsideDown = false;
        bool bTurned = false;
        for (; Place < Text.Len() && Text[Place] != ' '; ++Place)
        {
            bMirrored = bMirrored || Text[Place] == 'x';
            bUpsideDown = bUpsideDown || Text[Place] == 'y';
            bTurned = bTurned || Text[Place] == 't';
        }
        if (!Found(FTile(Number, bMirrored, bUpsideDown, bTurned), Count))
        {
            return;
        }
    }
}

void LTileTextLibrary::Read(FStringView Text, TArrayView<FTile> Cells)
{
    int32 Next = 0;
    EachRun(Text, [&Cells, &Next](FTile Tile, int32 Count)
    {
        for (const int32 End = LMathLibrary::Min(Next + Count, Cells.Num()); Next < End; ++Next)
        {
            Cells[Next] = Tile;
        }
        return Next < Cells.Num();
    });
    for (; Next < Cells.Num(); ++Next)
    {
        Cells[Next] = FTile();
    }
}

FTile LTileTextLibrary::ReadOne(FStringView Text, int32 Place)
{
    FTile Wanted;
    int32 Next = 0;
    EachRun(Text, [&Wanted, &Next, Place](FTile Tile, int32 Count)
    {
        Next += Count;
        Wanted = Next > Place ? Tile : FTile();
        return Next <= Place;
    });
    return Wanted;
}
