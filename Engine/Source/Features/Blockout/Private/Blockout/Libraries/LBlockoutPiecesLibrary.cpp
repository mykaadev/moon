#include "Blockout/Libraries/LBlockoutPiecesLibrary.h"

#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"

/** How near a plane a place counts as on it, in centimeters */
static constexpr double PlaneError = 0.01;

/** How near each other two points are one, and how near a side a point lies on it, in centimeters */
static constexpr float PointError = 0.03f;

/** The product of A and B along each other */
static double Dot(const FDoubleVector& A, const FDoubleVector& B)
{
    return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
}

/** The product of A and B across both */
static FDoubleVector Cross(const FDoubleVector& A, const FDoubleVector& B)
{
    return FDoubleVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X);
}

FBlockoutSolid LBlockoutPiecesLibrary::Combine(const FBlockoutSolid& First, const FBlockoutSolid& Second, EBlockoutCombine How)
{
    TArray<FPiece> A = MakePieces(First, 0);
    TArray<FPiece> B = MakePieces(Second, First.Faces.Num());

    // Cutting B out of A leaves what is not in both "not A" and B, and what both share is what neither "not" has
    if (How != EBlockoutCombine::Join)
    {
        Invert(A);
    }
    if (How == EBlockoutCombine::Keep)
    {
        Invert(B);
    }
    TArray<FPiece> United = Unite(A, B);
    if (How != EBlockoutCombine::Join)
    {
        Invert(United);
    }
    return Join(United);
}

FBlockoutSolid LBlockoutPiecesLibrary::Slice(const FBlockoutSolid& Solid, const FVector& Point, const FVector& Normal)
{
    FPiecePlane Plane;
    Plane.Normal = FDoubleVector::From(Normal);
    Plane.Offset = Dot(Plane.Normal, FDoubleVector::From(Point));
    TArray<FPiece> Front;
    TArray<FPiece> Back;
    for (const FPiece& Piece : MakePieces(Solid, 0))
    {
        bool bInPlane = false;
        Split(Piece, Plane, Front, Back, bInPlane);
    }

    // The two halves of a face must not be joined again, and are sides of their own
    const int32 Sides = LBlockoutSolidsLibrary::GetFreeSide(Solid);
    for (FPiece& Piece : Back)
    {
        Piece.Source += Solid.Faces.Num();
        Piece.Side += Sides;
    }
    Front.Append(MoveTemp(Back));
    FBlockoutSolid Sliced = Join(Front);

    // Many slices must not run out of numbers
    TArray<int32> Used;
    for (FBlockoutFace& Face : Sliced.Faces)
    {
        int32 Side = Used.Find(Face.Side);
        if (Side == IndexNone)
        {
            Side = Used.Num();
            Used.Add(Face.Side);
        }
        Face.Side = Side;
    }
    return Sliced;
}

TArray<LBlockoutPiecesLibrary::FPiece> LBlockoutPiecesLibrary::MakePieces(const FBlockoutSolid& Solid, int32 FirstSource)
{
    TArray<FPiece> Pieces;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        const FBlockoutFace& Source = Solid.Faces[Face];
        FPiece Piece;
        for (const int32 Corner : Source.Corners)
        {
            Piece.Corners.Add(FDoubleVector::From(Solid.Points[Corner]));
        }
        Piece.Plane = GetPlane(Piece.Corners);
        Piece.Source = FirstSource + Face;
        Piece.Material = Source.Material;
        Piece.Side = Source.Side;
        const bool bBent = Piece.Corners.ContainsByPredicate([&Piece](const FDoubleVector& Corner)
        {
            return LMathLibrary::Abs(Dot(Piece.Plane.Normal, Corner) - Piece.Plane.Offset) > PlaneError;
        });
        bool bInward = false;
        const int32 Count = Source.Corners.Num();
        for (int32 Corner = 0; Corner < Count; ++Corner)
        {
            const FVector& Point = Solid.Points[Source.Corners[Corner]];
            const FVector Before = Point - Solid.Points[Source.Corners[(Corner + Count - 1) % Count]];
            const FVector After = Solid.Points[Source.Corners[(Corner + 1) % Count]] - Point;
            bInward = bInward
                || Dot(FDoubleVector::From(FVector::CrossProduct(Before.GetSafeNormal(), After.GetSafeNormal())), Piece.Plane.Normal)
                    < -1.0e-4;
        }
        if (!bInward && !bBent)
        {
            Pieces.Add(MoveTemp(Piece));
            continue;
        }

        // Cutting works on flat outlines that bend inward nowhere; triangles always are. Beside a plane that its own
        // corners lie off, a solid would seem to go on without end
        const TArray<int32> Triangles = LBlockoutSolidsLibrary::Fill(Solid, Face);
        for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
        {
            Piece.Corners.Clear();
            for (const int32 Corner : {Triangles[Index], Triangles[Index + 2], Triangles[Index + 1]})
            {
                Piece.Corners.Add(FDoubleVector::From(Solid.Points[Corner]));
            }
            if (bBent)
            {
                Piece.Plane = GetPlane(Piece.Corners);
            }
            if (Piece.Plane.Normal == FDoubleVector())
            {
                // Corners on one line cover nothing, and have no plane
                continue;
            }
            Pieces.Add(Piece);
        }
    }
    return Pieces;
}

LBlockoutPiecesLibrary::FPiecePlane LBlockoutPiecesLibrary::GetPlane(const TArray<FDoubleVector>& Corners)
{
    // From all corners, so that no single corner decides
    FDoubleVector Sum;
    FDoubleVector Normal;
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        Sum += Corners[Index];
        if (Index > 1)
        {
            Normal += Cross(Corners[Index - 1] - Corners[0], Corners[Index] - Corners[0]);
        }
    }
    FPiecePlane Plane;
    const double Length = Normal.Length();
    Plane.Normal = Length > 0.0 ? Normal * (1.0 / Length) : FDoubleVector();
    Plane.Offset = Dot(Plane.Normal, Sum) / static_cast<double>(LMathLibrary::Max(Corners.Num(), 1));
    return Plane;
}

void LBlockoutPiecesLibrary::Invert(TArray<FPiece>& Pieces)
{
    for (FPiece& Piece : Pieces)
    {
        for (int32 Index = 0; Index < Piece.Corners.Num() / 2; ++Index)
        {
            Swap(Piece.Corners[Index], Piece.Corners[Piece.Corners.Num() - 1 - Index]);
        }
        Piece.Plane.Normal = Piece.Plane.Normal * -1.0;
        Piece.Plane.Offset = -Piece.Plane.Offset;
    }
}

void LBlockoutPiecesLibrary::Split(const FPiece& Piece, const FPiecePlane& Plane, TArray<FPiece>& OutFront, TArray<FPiece>& OutBack,
    bool& bOutInPlane)
{
    bool bFront = false;
    bool bBack = false;
    TArray<double> Heights;
    for (const FDoubleVector& Corner : Piece.Corners)
    {
        const double Height = Dot(Plane.Normal, Corner) - Plane.Offset;
        Heights.Add(Height);
        bFront = bFront || Height > PlaneError;
        bBack = bBack || Height < -PlaneError;
    }
    bOutInPlane = !bFront && !bBack;
    if (!bFront || !bBack)
    {
        const bool bBefore = bOutInPlane ? Dot(Plane.Normal, Piece.Plane.Normal) > 0.0 : bFront;
        (bBefore ? OutFront : OutBack).Add(Piece);
        return;
    }
    FPiece Front = Piece;
    FPiece Back = Piece;
    Front.Corners.Clear();
    Back.Corners.Clear();
    for (int32 Index = 0; Index < Piece.Corners.Num(); ++Index)
    {
        const int32 Next = (Index + 1) % Piece.Corners.Num();
        const double Height = Heights[Index];
        if (Height >= -PlaneError)
        {
            Front.Corners.Add(Piece.Corners[Index]);
        }
        if (Height <= PlaneError)
        {
            Back.Corners.Add(Piece.Corners[Index]);
        }
        const bool bCrosses = (Height > PlaneError && Heights[Next] < -PlaneError) || (Height < -PlaneError && Heights[Next] > PlaneError);
        if (bCrosses)
        {
            const FDoubleVector Crossing =
                Piece.Corners[Index] + (Piece.Corners[Next] - Piece.Corners[Index]) * (Height / (Height - Heights[Next]));
            Front.Corners.Add(Crossing);
            Back.Corners.Add(Crossing);
        }
    }
    if (Front.Corners.Num() >= 3)
    {
        OutFront.Add(MoveTemp(Front));
    }
    if (Back.Corners.Num() >= 3)
    {
        OutBack.Add(MoveTemp(Back));
    }
}

TArray<LBlockoutPiecesLibrary::FNode> LBlockoutPiecesLibrary::MakeTree(const TArray<FPiece>& Pieces)
{
    // A place in the tree and the pieces that still have to go below it
    struct FWaiting final
    {
        int32 Node = 0;
        TArray<FPiece> Pieces;
    };
    TArray<FNode> Tree;
    if (Pieces.IsEmpty())
    {
        return Tree;
    }
    TArray<FWaiting> Open;
    Tree.Emplace();
    Open.Add(FWaiting(0, Pieces));
    while (!Open.IsEmpty())
    {
        // The plane stands for the first piece, even one that lies a little off it, so each place uses up a piece
        const FWaiting Waiting = Open.Pop();
        const FPiecePlane Plane = Waiting.Pieces[0].Plane;
        TArray<FPiece> Front;
        TArray<FPiece> Back;
        for (int32 Index = 1; Index < Waiting.Pieces.Num(); ++Index)
        {
            const int32 HadFront = Front.Num();
            const int32 HadBack = Back.Num();
            bool bInPlane = false;
            Split(Waiting.Pieces[Index], Plane, Front, Back, bInPlane);
            if (bInPlane)
            {
                // The plane stands for this one too
                Front.SetNum(HadFront);
                Back.SetNum(HadBack);
            }
        }
        Tree[Waiting.Node].Plane = Plane;
        if (!Front.IsEmpty())
        {
            Tree[Waiting.Node].Front = Tree.Num();
            Open.Add(FWaiting(Tree.Num(), MoveTemp(Front)));
            Tree.Emplace();
        }
        if (!Back.IsEmpty())
        {
            Tree[Waiting.Node].Back = Tree.Num();
            Open.Add(FWaiting(Tree.Num(), MoveTemp(Back)));
            Tree.Emplace();
        }
    }
    return Tree;
}

TArray<LBlockoutPiecesLibrary::FPiece> LBlockoutPiecesLibrary::Clip(const TArray<FNode>& Tree, const TArray<FPiece>& Pieces)
{
    if (Tree.IsEmpty())
    {
        return Pieces;
    }

    // A piece on its way through the tree, and the place it has reached
    struct FOnWay final
    {
        int32 Node = 0;
        FPiece Piece;
    };
    TArray<FPiece> Outside;
    TArray<FOnWay> Open;
    for (const FPiece& Whole : Pieces)
    {
        // A piece that no part is taken from stays whole, whatever planes it crosses
        TArray<FPiece> Left;
        bool bTaken = false;
        Open.Add(FOnWay(0, Whole));
        while (!Open.IsEmpty())
        {
            const FOnWay Next = Open.Pop();
            const FNode& Node = Tree[Next.Node];
            TArray<FPiece> Front;
            TArray<FPiece> Back;
            bool bInPlane = false;
            Split(Next.Piece, Node.Plane, Front, Back, bInPlane);
            for (FPiece& Piece : Front)
            {
                if (Node.Front == IndexNone)
                {
                    Left.Add(MoveTemp(Piece));
                }
                else
                {
                    Open.Add(FOnWay(Node.Front, MoveTemp(Piece)));
                }
            }
            for (FPiece& Piece : Back)
            {
                if (Node.Back == IndexNone)
                {
                    bTaken = true;
                }
                else
                {
                    Open.Add(FOnWay(Node.Back, MoveTemp(Piece)));
                }
            }
        }
        if (!bTaken)
        {
            Outside.Add(Whole);
            continue;
        }
        Outside.Append(MoveTemp(Left));
    }
    return Outside;
}

TArray<LBlockoutPiecesLibrary::FPiece> LBlockoutPiecesLibrary::Unite(const TArray<FPiece>& First, const TArray<FPiece>& Second)
{
    // Faces of both that lie on each other stay only once, as the second round takes those of Second away
    TArray<FPiece> United = Clip(MakeTree(Second), First);
    const TArray<FNode> Tree = MakeTree(First);
    TArray<FPiece> Other = Clip(Tree, Second);
    Invert(Other);
    Other = Clip(Tree, Other);
    Invert(Other);
    United.Append(MoveTemp(Other));
    return United;
}

FBlockoutSolid LBlockoutPiecesLibrary::Join(const TArray<FPiece>& Pieces)
{
    FBlockoutSolid Solid;
    TArray<int32> Sources;
    for (const FPiece& Piece : Pieces)
    {
        FBlockoutFace Face;
        Face.Material = Piece.Material;
        Face.Side = Piece.Side;
        for (const FDoubleVector& Corner : Piece.Corners)
        {
            const FVector Location = Corner.ToVector();
            int32 Point = Solid.Points.IndexOfByPredicate([&Location](const FVector& Each)
            {
                return (Each - Location).LengthSquared() < PointError * PointError;
            });
            if (Point == IndexNone)
            {
                Point = Solid.Points.Num();
                Solid.Points.Add(Location);
            }
            if (Face.Corners.IsEmpty() || (Face.Corners.Last() != Point && Face.Corners[0] != Point))
            {
                Face.Corners.Add(Point);
            }
        }
        if (Face.Corners.Num() >= 3)
        {
            Solid.Faces.Add(MoveTemp(Face));
            Sources.Add(Piece.Source);
        }
    }
    ShareSides(Solid);
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        // Each joined piece can touch pieces that were tried before, so they are tried again
        for (int32 Other = Face + 1; Other < Solid.Faces.Num(); ++Other)
        {
            if (Sources[Other] == Sources[Face] && JoinOutlines(Solid.Faces[Face].Corners, Solid.Faces[Other].Corners))
            {
                Solid.Faces.RemoveAt(Other);
                Sources.RemoveAt(Other);
                Other = Face;
            }
        }
    }
    DropStraight(Solid);
    return Solid;
}

void LBlockoutPiecesLibrary::ShareSides(FBlockoutSolid& Solid)
{
    // A point on a side and how far along it is
    struct FOnSide final
    {
        float Along = 0.0f;
        int32 Point = 0;
    };
    for (FBlockoutFace& Face : Solid.Faces)
    {
        TArray<int32> Corners;
        for (int32 Index = 0; Index < Face.Corners.Num(); ++Index)
        {
            const int32 From = Face.Corners[Index];
            const int32 To = Face.Corners[(Index + 1) % Face.Corners.Num()];
            const FVector Start = Solid.Points[From];
            const FVector Way = Solid.Points[To] - Start;
            const float Length = Way.Length();
            const FVector Direction = Way / LMathLibrary::Max(Length, 1.0e-6f);
            TArray<FOnSide> Between;
            for (int32 Point = 0; Point < Solid.Points.Num(); ++Point)
            {
                const FVector Off = Solid.Points[Point] - Start;
                const float Along = FVector::DotProduct(Off, Direction);
                if (Along > PointError && Along < Length - PointError
                    && (Off - Direction * Along).LengthSquared() < PointError * PointError)
                {
                    Between.Add(FOnSide(Along, Point));
                }
            }
            Between.Sort([](const FOnSide& A, const FOnSide& B)
            {
                return A.Along < B.Along;
            });
            Corners.Add(From);
            for (const FOnSide& Each : Between)
            {
                Corners.Add(Each.Point);
            }
        }
        Face.Corners = MoveTemp(Corners);
    }
}

bool LBlockoutPiecesLibrary::JoinOutlines(TArray<int32>& First, const TArray<int32>& Second)
{
    const int32 Count = First.Num();
    const int32 Others = Second.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const int32 A = First[Index];
        const int32 B = First[(Index + 1) % Count];
        for (int32 Other = 0; Other < Others; ++Other)
        {
            if (Second[Other] != B || Second[(Other + 1) % Others] != A)
            {
                continue;
            }

            // Around the first from B to A, then around the second from after A to before B
            TArray<int32> Outline;
            for (int32 Step = 0; Step < Count; ++Step)
            {
                Outline.Add(First[(Index + 1 + Step) % Count]);
            }
            for (int32 Step = 2; Step < Others; ++Step)
            {
                Outline.Add(Second[(Other + Step) % Others]);
            }

            // Where both share more than one side, the outline runs there and back again
            for (int32 Corner = 0; Corner < Outline.Num() && Outline.Num() > 2;)
            {
                const int32 Num = Outline.Num();
                if (Outline[(Corner + Num - 1) % Num] != Outline[(Corner + 1) % Num])
                {
                    ++Corner;
                    continue;
                }
                const int32 Next = (Corner + 1) % Num;
                Outline.RemoveAt(LMathLibrary::Max(Corner, Next));
                Outline.RemoveAt(LMathLibrary::Min(Corner, Next));
                Corner = 0;
            }
            for (int32 Corner = 0; Corner < Outline.Num(); ++Corner)
            {
                for (int32 Later = Corner + 1; Later < Outline.Num(); ++Later)
                {
                    if (Outline[Corner] == Outline[Later])
                    {
                        // Around a hole, or touching itself
                        return false;
                    }
                }
            }
            if (Outline.Num() < 3)
            {
                return false;
            }
            First = MoveTemp(Outline);
            return true;
        }
    }
    return false;
}

void LBlockoutPiecesLibrary::DropStraight(FBlockoutSolid& Solid)
{
    // A point goes when it lies in the middle of the same straight side in every face
    TArray<uint8> Needed;
    TArray<FBlockoutEdge> Beside;
    Needed.SetNum(Solid.Points.Num(), 0);
    Beside.SetNum(Solid.Points.Num());
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        const int32 Count = Face.Corners.Num();
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const int32 Point = Face.Corners[Index];
            const FBlockoutEdge Ends(Face.Corners[(Index + Count - 1) % Count], Face.Corners[(Index + 1) % Count]);
            const FVector In = (Solid.Points[Point] - Solid.Points[Face.Corners[(Index + Count - 1) % Count]]).GetSafeNormal();
            const FVector Out = (Solid.Points[Face.Corners[(Index + 1) % Count]] - Solid.Points[Point]).GetSafeNormal();
            const bool bStraight = FVector::CrossProduct(In, Out).Length() < 1.0e-3f && FVector::DotProduct(In, Out) > 0.0f;
            const bool bSame = Beside[Point].First == IndexNone || Beside[Point] == Ends;
            Needed[Point] = Needed[Point] != 0 || !bStraight || !bSame ? 1 : 0;
            Beside[Point] = Ends;
        }
    }
    TArray<int32> Places;
    TArray<FVector> Points;
    for (int32 Point = 0; Point < Solid.Points.Num(); ++Point)
    {
        Places.Add(Needed[Point] != 0 ? Points.Num() : IndexNone);
        if (Needed[Point] != 0)
        {
            Points.Add(Solid.Points[Point]);
        }
    }
    for (int32 Index = Solid.Faces.Num() - 1; Index >= 0; --Index)
    {
        TArray<int32> Corners;
        for (const int32 Corner : Solid.Faces[Index].Corners)
        {
            if (Places[Corner] != IndexNone)
            {
                Corners.Add(Places[Corner]);
            }
        }
        if (Corners.Num() < 3)
        {
            Solid.Faces.RemoveAt(Index);
            continue;
        }
        Solid.Faces[Index].Corners = MoveTemp(Corners);
    }
    Solid.Points = MoveTemp(Points);
}
