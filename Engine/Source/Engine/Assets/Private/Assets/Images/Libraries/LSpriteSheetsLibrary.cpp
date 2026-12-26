#include "Assets/Images/Libraries/LSpriteSheetsLibrary.h"

// The alpha above which a pixel counts as drawn
static constexpr uint8 SeenAlpha = 12;

TArray<FSpritePiece> LSpriteSheetsLibrary::CutGrid(const FImage& Image, const FSpriteGrid& Grid)
{
    TArray<FSpritePiece> Pieces;
    const FVector2 Cell = FVector2(LMathLibrary::Max(Grid.CellSize.X, 1.0f), LMathLibrary::Max(Grid.CellSize.Y, 1.0f));
    const FVector2 Step = Cell + FVector2(LMathLibrary::Max(Grid.Spacing.X, 0.0f), LMathLibrary::Max(Grid.Spacing.Y, 0.0f));
    const FVector2 Start = FVector2(LMathLibrary::Max(Grid.Offset.X, 0.0f), LMathLibrary::Max(Grid.Offset.Y, 0.0f));
    for (float Y = Start.Y; Y + Cell.Y <= static_cast<float>(Image.Height); Y += Step.Y)
    {
        for (float X = Start.X; X + Cell.X <= static_cast<float>(Image.Width); X += Step.X)
        {
            FSpritePiece Piece;
            Piece.Position = FVector2(X, Y);
            Piece.Size = Cell;
            if (!Grid.bSkipEmpty || HasPixels(Image, Piece))
            {
                Pieces.Add(MoveTemp(Piece));
            }
        }
    }
    return Pieces;
}

bool LSpriteSheetsLibrary::HasPixels(const FImage& Image, const FSpritePiece& Piece)
{
    const int32 Right = LMathLibrary::Min(static_cast<int32>(Piece.Position.X + Piece.Size.X), Image.Width);
    const int32 Bottom = LMathLibrary::Min(static_cast<int32>(Piece.Position.Y + Piece.Size.Y), Image.Height);
    for (int32 Y = static_cast<int32>(Piece.Position.Y); Y < Bottom; ++Y)
    {
        for (int32 X = static_cast<int32>(Piece.Position.X); X < Right; ++X)
        {
            if (Image.Pixels[(Y * Image.Width + X) * 4 + 3] > SeenAlpha)
            {
                return true;
            }
        }
    }
    return false;
}

TArray<FSpritePiece> LSpriteSheetsLibrary::CutShapes(const FImage& Image)
{
    TArray<FSpritePiece> Pieces;
    const int32 Count = Image.Width * Image.Height;
    TArray<uint8> Seen;
    Seen.SetNum(Count);
    TArray<int32> Waiting;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Seen[Index] == 0 && Image.Pixels[Index * 4 + 3] > SeenAlpha)
        {
            Pieces.Add(TakeShape(Image, Index, Seen, Waiting));
        }
    }
    JoinOverlaps(Pieces);
    SortByRows(Pieces);
    return Pieces;
}

FSpritePiece LSpriteSheetsLibrary::TakeShape(const FImage& Image, int32 Start, TArray<uint8>& Seen, TArray<int32>& Waiting)
{
    int32 Left = Image.Width;
    int32 Top = Image.Height;
    int32 Right = 0;
    int32 Bottom = 0;
    Seen[Start] = 1;
    Waiting.Add(Start);
    while (!Waiting.IsEmpty())
    {
        const int32 Index = Waiting.Last();
        Waiting.RemoveAt(Waiting.Num() - 1);
        const int32 X = Index % Image.Width;
        const int32 Y = Index / Image.Width;
        Left = LMathLibrary::Min(Left, X);
        Top = LMathLibrary::Min(Top, Y);
        Right = LMathLibrary::Max(Right, X + 1);
        Bottom = LMathLibrary::Max(Bottom, Y + 1);
        for (int32 NextY = LMathLibrary::Max(Y - 1, 0); NextY <= LMathLibrary::Min(Y + 1, Image.Height - 1); ++NextY)
        {
            for (int32 NextX = LMathLibrary::Max(X - 1, 0); NextX <= LMathLibrary::Min(X + 1, Image.Width - 1); ++NextX)
            {
                const int32 Next = NextY * Image.Width + NextX;
                if (Seen[Next] == 0 && Image.Pixels[Next * 4 + 3] > SeenAlpha)
                {
                    Seen[Next] = 1;
                    Waiting.Add(Next);
                }
            }
        }
    }
    FSpritePiece Piece;
    Piece.Position = FVector2(static_cast<float>(Left), static_cast<float>(Top));
    Piece.Size = FVector2(static_cast<float>(Right - Left), static_cast<float>(Bottom - Top));
    return Piece;
}

void LSpriteSheetsLibrary::JoinOverlaps(TArray<FSpritePiece>& Pieces)
{
    // A joined box may reach another one, so look again until none is left
    bool bJoined = true;
    while (bJoined)
    {
        bJoined = false;
        for (int32 First = 0; First < Pieces.Num(); ++First)
        {
            for (int32 Second = Pieces.Num() - 1; Second > First; --Second)
            {
                const FVector2 LowA = Pieces[First].Position;
                const FVector2 HighA = LowA + Pieces[First].Size;
                const FVector2 LowB = Pieces[Second].Position;
                const FVector2 HighB = LowB + Pieces[Second].Size;
                if (LowA.X < HighB.X && LowB.X < HighA.X && LowA.Y < HighB.Y && LowB.Y < HighA.Y)
                {
                    const FVector2 Low = FVector2(LMathLibrary::Min(LowA.X, LowB.X), LMathLibrary::Min(LowA.Y, LowB.Y));
                    const FVector2 High = FVector2(LMathLibrary::Max(HighA.X, HighB.X), LMathLibrary::Max(HighA.Y, HighB.Y));
                    Pieces[First].Position = Low;
                    Pieces[First].Size = High - Low;
                    Pieces.RemoveAt(Second);
                    bJoined = true;
                }
            }
        }
    }
}

void LSpriteSheetsLibrary::SortByRows(TArray<FSpritePiece>& Pieces)
{
    Pieces.Sort([](const FSpritePiece& Left, const FSpritePiece& Right)
    {
        return Left.Position.Y < Right.Position.Y;
    });
    TArray<FSpritePiece> Sorted;
    while (!Pieces.IsEmpty())
    {
        // A box whose middle is above the bottom of the highest one is in its row
        const float Bottom = Pieces[0].Position.Y + Pieces[0].Size.Y;
        TArray<FSpritePiece> Row;
        TArray<FSpritePiece> Below;
        for (const FSpritePiece& Piece : Pieces)
        {
            (Piece.Position.Y + Piece.Size.Y * 0.5f < Bottom ? Row : Below).Add(Piece);
        }
        Row.Sort([](const FSpritePiece& Left, const FSpritePiece& Right)
        {
            return Left.Position.X < Right.Position.X;
        });
        Sorted.Append(Row);
        Pieces = MoveTemp(Below);
    }
    Pieces = MoveTemp(Sorted);
}

void LSpriteSheetsLibrary::KeepNames(TArray<FSpritePiece>& Pieces, const TArray<FSpritePiece>& Old, FStringView Base)
{
    TArray<uint8> Taken;
    Taken.SetNum(Old.Num());
    for (FSpritePiece& Piece : Pieces)
    {
        const FVector2 Low = Piece.Position;
        const FVector2 High = Low + Piece.Size;
        for (int32 Index = 0; Index < Old.Num() && Piece.Name.IsEmpty(); ++Index)
        {
            const FVector2 Middle = Old[Index].Position + Old[Index].Size * 0.5f;
            if (Taken[Index] == 0 && Middle.X >= Low.X && Middle.X < High.X && Middle.Y >= Low.Y && Middle.Y < High.Y)
            {
                Taken[Index] = 1;
                Piece.Name = Old[Index].Name;
                Piece.Pivot = Old[Index].Pivot;
            }
        }
    }
    for (int32 Index = 0; Index < Pieces.Num(); ++Index)
    {
        if (Pieces[Index].Name.IsEmpty())
        {
            Pieces[Index].Name = MakeName(Pieces, FString::Format("{}_{}", Base, Index));
        }
    }
}

FString LSpriteSheetsLibrary::MakeName(const TArray<FSpritePiece>& Pieces, FStringView Base, int32 Except)
{
    const auto IsTaken = [&Pieces, Except](FStringView Name)
    {
        const int32 Found = Pieces.IndexOfByPredicate([Name](const FSpritePiece& Piece)
        {
            return Piece.Name == Name;
        });
        return Found != IndexNone && Found != Except;
    };
    FString Name = FString(Base);
    for (int32 Number = 2; IsTaken(Name); ++Number)
    {
        Name = FString::Format("{}_{}", Base, Number);
    }
    return Name;
}
