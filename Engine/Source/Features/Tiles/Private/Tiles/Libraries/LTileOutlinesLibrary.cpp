#include "Tiles/Libraries/LTileOutlinesLibrary.h"

#include "Tiles/Types/FTileChunk.h"

/** Adds what is in Own and not in Cut to Out; the spans of each do not overlap */
static void Subtract(const TArray<FTileSpan>& Own, const TArray<FTileSpan>& Cut, TArray<FTileSpan>& Out)
{
    for (const FTileSpan Whole : Own)
    {
        TArray<FTileSpan> Left = {Whole};
        for (const FTileSpan Away : Cut)
        {
            TArray<FTileSpan> Next;
            for (const FTileSpan Span : Left)
            {
                if (Away.From >= Span.To || Away.To <= Span.From)
                {
                    Next.Add(Span);
                    continue;
                }
                if (Away.From > Span.From)
                {
                    Next.Add(FTileSpan(Span.From, Away.From));
                }
                if (Away.To < Span.To)
                {
                    Next.Add(FTileSpan(Away.To, Span.To));
                }
            }
            Left = MoveTemp(Next);
        }
        Out.Append(Left);
    }
}

/** True when both are one span, the same: what most neighbors have */
static bool IsSameSpan(const TArray<FTileSpan>& A, const TArray<FTileSpan>& B)
{
    return A.Num() == 1 && B.Num() == 1 && A[0].From == B[0].From && A[0].To == B[0].To;
}

TArray<LTileOutlinesLibrary::FSide> LTileOutlinesLibrary::GatherSides(const FTilesAround& Around, const FTileShapes& Shapes, bool bOneWay)
{
    static constexpr int32 Across = FTileChunk::Across;
    static constexpr int32 Units = FTileShape::Units;

    // What is solid in the chunk and two cells around it: the sides of the cells right beside it depend on those
    static constexpr int32 Beside = Reach;
    static constexpr int32 Width = Across + 2 * Beside;
    const FTileShape* Solid[Width * Width];
    for (int32 Y = -Beside; Y < Across + Beside; ++Y)
    {
        const int32 Row = Y < 0 ? 0 : Y < Across ? 1 : 2;
        for (int32 X = -Beside; X < Across + Beside; ++X)
        {
            const FTile* const Tiles = Around.Chunks[Row * 3 + (X < 0 ? 0 : X < Across ? 1 : 2)];
            Solid[(Y + Beside) * Width + X + Beside] = Tiles != nullptr ? Shapes.Find(Tiles[FTileChunk::GetPlace(FTileCell(X, Y))]) : nullptr;
        }
    }

    TArray<FSide> Sides;
    TArray<FTileSpan> Spans;
    for (int32 Y = -1; Y <= Across; ++Y)
    {
        for (int32 X = -1; X <= Across; ++X)
        {
            const FTileShape* const* const At = &Solid[(Y + Beside) * Width + X + Beside];
            if (*At == nullptr || (*At)->bOneWay != bOneWay)
            {
                continue;
            }
            const FTileShape& Shape = **At;
            const bool bOwn = X >= 0 && Y >= 0 && X < Across && Y < Across;
            const auto Add = [&Sides, X, Y, bOwn](const FTileSide& Line)
            {
                FSide& Side = Sides.Emplace();
                Side.Line = FTileSide(Line.FromX + X * Units, Line.FromY + Y * Units, Line.ToX + X * Units, Line.ToY + Y * Units);
                Side.bOwn = bOwn;
            };
            for (const FTileSide& Inner : Shape.Inner)
            {
                Add(Inner);
            }

            // Of each border, what the tile beside it leaves free. What is solid from all sides also hides what is one way, but not the other way around
            const FTileShape* const Neighbors[] = {At[-Width], At[1], At[Width], At[-1]};
            for (int32 Border = 0; Border < 4; ++Border)
            {
                const TArray<FTileSpan>& Own = Shape.Borders[Border];
                const FTileShape* const Neighbor = Neighbors[Border];
                const bool bHides = Neighbor != nullptr && (bOneWay || !Neighbor->bOneWay);
                const TArray<FTileSpan>* const Facing = bHides ? &Neighbor->Borders[(Border + 2) % 4] : nullptr;
                if (Own.IsEmpty() || (Facing != nullptr && IsSameSpan(Own, *Facing)))
                {
                    continue;
                }
                Spans.SetNum(0);
                Facing != nullptr ? Subtract(Own, *Facing, Spans) : Spans.Append(Own);
                for (const FTileSpan Span : Spans)
                {
                    Add(Border == FTileShape::Bottom    ? FTileSide(Span.From, 0, Span.To, 0)
                            : Border == FTileShape::Right ? FTileSide(Units, Span.From, Units, Span.To)
                            : Border == FTileShape::Top   ? FTileSide(Span.To, Units, Span.From, Units)
                                                          : FTileSide(0, Span.To, 0, Span.From));
                }
            }
        }
    }
    return Sides;
}

void LTileOutlinesLibrary::AddJoined(TArray<FSide>& Sides, bool bOneWay, FVector2 Start, FVector2 UnitSize, FOutline2D& Out)
{
    // The sides by where they start and by where they end
    const auto IsBefore = [](int32 LeftX, int32 LeftY, int32 RightX, int32 RightY) { return LeftY != RightY ? LeftY < RightY : LeftX < RightX; };
    Sides.Sort([&IsBefore](const FSide& Left, const FSide& Right) { return IsBefore(Left.Line.FromX, Left.Line.FromY, Right.Line.FromX, Right.Line.FromY); });
    TArray<int32> ByEnd;
    for (int32 Index = 0; Index < Sides.Num(); ++Index)
    {
        ByEnd.Add(Index);
    }
    ByEnd.Sort([&Sides, &IsBefore](int32 Left, int32 Right)
    {
        return IsBefore(Sides[Left].Line.ToX, Sides[Left].Line.ToY, Sides[Right].Line.ToX, Sides[Right].Line.ToY);
    });

    // The side that goes on from another. Where the corners of two solid parts meet there are two, and the one that turns left the most is of the same part
    const auto GetTurn = [&Sides](int32 First, int32 Second)
    {
        const FTileSide& A = Sides[First].Line;
        const FTileSide& B = Sides[Second].Line;
        const FVector2 Way = FVector2(static_cast<float>(A.ToX - A.FromX), static_cast<float>(A.ToY - A.FromY));
        const FVector2 Next = FVector2(static_cast<float>(B.ToX - B.FromX), static_cast<float>(B.ToY - B.FromY));
        return LMathLibrary::Atan2(Way.X * Next.Y - Way.Y * Next.X, FVector2::DotProduct(Way, Next));
    };
    const auto FindAt = [&](int32 Side, bool bNext)
    {
        const FTileSide& Line = Sides[Side].Line;
        const int32 X = bNext ? Line.ToX : Line.FromX;
        const int32 Y = bNext ? Line.ToY : Line.FromY;
        const auto GetSide = [&ByEnd, bNext](int32 Place) { return bNext ? Place : ByEnd[Place]; };
        const auto GetX = [&Sides, bNext](int32 Index) { return bNext ? Sides[Index].Line.FromX : Sides[Index].Line.ToX; };
        const auto GetY = [&Sides, bNext](int32 Index) { return bNext ? Sides[Index].Line.FromY : Sides[Index].Line.ToY; };
        int32 First = 0;
        int32 End = Sides.Num();
        while (First < End)
        {
            const int32 Middle = (First + End) / 2;
            const int32 Index = GetSide(Middle);
            IsBefore(GetX(Index), GetY(Index), X, Y) ? First = Middle + 1 : End = Middle;
        }
        int32 Best = IndexNone;
        for (; First < Sides.Num() && GetX(GetSide(First)) == X && GetY(GetSide(First)) == Y; ++First)
        {
            const int32 Index = GetSide(First);
            const auto Turn = [&](int32 Other) { return bNext ? GetTurn(Side, Other) : GetTurn(Other, Side); };
            Best = Best == IndexNone || Turn(Index) > Turn(Best) ? Index : Best;
        }
        return Best;
    };
    const auto GoesOn = [&Sides](int32 First, int32 Second)
    {
        const FTileSide& A = Sides[First].Line;
        const FTileSide& B = Sides[Second].Line;
        const int64 WayX = A.ToX - A.FromX;
        const int64 WayY = A.ToY - A.FromY;
        const int64 NextX = B.ToX - B.FromX;
        const int64 NextY = B.ToY - B.FromY;
        return Sides[Second].bOwn && WayX * NextY == WayY * NextX && WayX * NextX + WayY * NextY > 0;
    };

    const auto ToPlace = [Start, UnitSize](int32 X, int32 Y) { return Start + FVector2(static_cast<float>(X) * UnitSize.X, static_cast<float>(Y) * UnitSize.Y); };
    for (int32 Index = 0; Index < Sides.Num(); ++Index)
    {
        // Only from the first of those in one line. Of what is one way only the top stops anything
        const FTileSide& Line = Sides[Index].Line;
        if (!Sides[Index].bOwn || (bOneWay && Line.ToX >= Line.FromX))
        {
            continue;
        }
        const int32 Before = FindAt(Index, false);
        if (Before != IndexNone && Sides[Before].bOwn && GoesOn(Before, Index))
        {
            continue;
        }
        int32 Last = Index;
        int32 After = FindAt(Last, true);
        while (After != IndexNone && GoesOn(Last, After))
        {
            Last = After;
            After = FindAt(Last, true);
        }
        FOutlineSide2D& Side = Out.Sides.Emplace();
        Side.bOneWay = bOneWay;
        Side.From = ToPlace(Line.FromX, Line.FromY);
        Side.To = ToPlace(Sides[Last].Line.ToX, Sides[Last].Line.ToY);
        const FVector2 Way = Side.To - Side.From;
        Side.Before = Before != IndexNone ? ToPlace(Sides[Before].Line.FromX, Sides[Before].Line.FromY) : Side.From - Way;
        Side.After = After != IndexNone ? ToPlace(Sides[After].Line.ToX, Sides[After].Line.ToY) : Side.To + Way;
    }
}

TSharedPtr<const FOutline2D> LTileOutlinesLibrary::Make(const FTilesAround& Around, const FTileShapes& Shapes, FTileCell Chunk, FVector2 CellSize)
{
    static constexpr float Units = static_cast<float>(FTileShape::Units);
    const FVector2 Start = FVector2(static_cast<float>(Chunk.X * FTileChunk::Across) * CellSize.X, static_cast<float>(Chunk.Y * FTileChunk::Across) * CellSize.Y);
    const TSharedPtr<FOutline2D> Made = MakeShared<FOutline2D>();
    for (const bool bOneWay : {false, true})
    {
        TArray<FSide> Sides = GatherSides(Around, Shapes, bOneWay);
        AddJoined(Sides, bOneWay, Start, CellSize / Units, *Made);
    }
    if (Made->Sides.IsEmpty())
    {
        return nullptr;
    }
    Made->Min = Made->Sides[0].From;
    Made->Max = Made->Min;
    for (const FOutlineSide2D& Side : Made->Sides)
    {
        Made->Min = FVector2(LMathLibrary::Min(Made->Min.X, LMathLibrary::Min(Side.From.X, Side.To.X)), LMathLibrary::Min(Made->Min.Y, LMathLibrary::Min(Side.From.Y, Side.To.Y)));
        Made->Max = FVector2(LMathLibrary::Max(Made->Max.X, LMathLibrary::Max(Side.From.X, Side.To.X)), LMathLibrary::Max(Made->Max.Y, LMathLibrary::Max(Side.From.Y, Side.To.Y)));
    }
    return Made;
}
