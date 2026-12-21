#include "Assembly/Library/FAssembly.h"

namespace
{
    inline constexpr FLogCategory LogAssembly("Assembly");

    /** How far two rooms may reach into each other and still count as touching, in centimeters */
    constexpr float Touch = 1.0f;

    // The room that a placed piece takes: a box turned about up
    struct FRoom
    {
        /** Its middle seen from above */
        FVector2 Center;

        /** The ways its sides face, seen from above */
        FVector2 AxisX;
        FVector2 AxisY;

        /** Half its size along its axes, less what touching allows */
        FVector2 Half;

        /** Its lowest and highest heights */
        float MinZ = 0.0f;
        float MaxZ = 0.0f;

        /** The box around it on the world's axes, seen from above */
        FVector2 Low;
        FVector2 High;
    };

    // A piece that may fill a socket, in the order to try
    struct FCandidate
    {
        /** Its pool and its index in it */
        int32 Pool = 0;
        int32 Piece = 0;

        /** The random key that weighted it; the largest goes first */
        float Key = 0.0f;

        /** True when it comes from a fallback pool */
        bool bFallback = false;
    };

    // A socket waiting for a piece
    struct FOpen
    {
        /** The placed piece and its socket */
        int32 Placement = 0;
        int32 Socket = 0;
    };

    /** Yaw in degrees brought to 0 up to 360 */
    float Unwind(float Yaw)
    {
        return Yaw - 360.0f * FMath::Floor(Yaw / 360.0f);
    }

    /** The room that Piece takes with its origin at Location, turned Yaw degrees about up */
    FRoom MakeRoom(const FAssemblyPiece& Piece, const FVector& Location, float Yaw)
    {
        const FVector Low = FVector::Min(Piece.BoundsMin, Piece.BoundsMax);
        const FVector High = FVector::Max(Piece.BoundsMin, Piece.BoundsMax);
        const FVector Middle = Location + FAssembly::TurnAboutUp((Low + High) * 0.5f, Yaw);
        const float Radians = FMath::DegreesToRadians(Yaw);
        FRoom Room;
        Room.Center = FVector2(Middle.X, Middle.Y);
        Room.AxisX = FVector2::FromAngle(Radians);
        Room.AxisY = FVector2::FromAngle(Radians + 1.57079633f);
        Room.Half = FVector2(FMath::Max((High.X - Low.X) * 0.5f - Touch, 0.0f), FMath::Max((High.Y - Low.Y) * 0.5f - Touch, 0.0f));
        Room.MinZ = Location.Z + Low.Z + Touch;
        Room.MaxZ = Location.Z + High.Z - Touch;
        const FVector2 Reach = FVector2(
            Room.Half.X * FMath::Abs(Room.AxisX.X) + Room.Half.Y * FMath::Abs(Room.AxisY.X),
            Room.Half.X * FMath::Abs(Room.AxisX.Y) + Room.Half.Y * FMath::Abs(Room.AxisY.Y));
        Room.Low = Room.Center - Reach;
        Room.High = Room.Center + Reach;
        return Room;
    }

    /** True when the rooms A and B overlap: by their heights, then by the separating sides seen from above */
    bool Overlap(const FRoom& A, const FRoom& B)
    {
        if (A.MaxZ <= B.MinZ || B.MaxZ <= A.MinZ || A.High.X <= B.Low.X || B.High.X <= A.Low.X || A.High.Y <= B.Low.Y
            || B.High.Y <= A.Low.Y)
        {
            return false;
        }
        const FVector2 Between = B.Center - A.Center;
        const FVector2 Axes[4] = {A.AxisX, A.AxisY, B.AxisX, B.AxisY};
        for (const FVector2& Axis : Axes)
        {
            const float ReachA = A.Half.X * FMath::Abs(FVector2::DotProduct(A.AxisX, Axis)) + A.Half.Y * FMath::Abs(FVector2::DotProduct(A.AxisY, Axis));
            const float ReachB = B.Half.X * FMath::Abs(FVector2::DotProduct(B.AxisX, Axis)) + B.Half.Y * FMath::Abs(FVector2::DotProduct(B.AxisY, Axis));
            if (FMath::Abs(FVector2::DotProduct(Between, Axis)) >= ReachA + ReachB)
            {
                return false;
            }
        }
        return true;
    }

    /** True when every corner of Room, seen from above, is within Distance of Start; any distance when it is 0 */
    bool IsWithin(const FRoom& Room, const FVector& Start, float Distance)
    {
        if (Distance <= 0.0f)
        {
            return true;
        }
        const FVector2 From = FVector2(Start.X, Start.Y);
        for (const float SignX : {-1.0f, 1.0f})
        {
            for (const float SignY : {-1.0f, 1.0f})
            {
                const FVector2 Corner = Room.Center + Room.AxisX * (Room.Half.X * SignX) + Room.AxisY * (Room.Half.Y * SignY);
                if (FVector2::DistanceSquared(From, Corner) > Distance * Distance)
                {
                    return false;
                }
            }
        }
        return true;
    }

    /** The pieces of Pool in a random order in which a heavier piece tends to come first; none of weight 0 */
    void AddCandidates(const FPieceSet& Set, int32 Pool, bool bFallback, MRandomStream& Random, TArray<FCandidate>& Into)
    {
        if (Pool == IndexNone)
        {
            return;
        }
        TArray<FCandidate> Pieces;
        const TArray<FAssemblyPiece>& All = Set.Pools[Pool].Pieces;
        for (int32 Index = 0; Index < All.Num(); ++Index)
        {
            if (All[Index].Weight > 0.0f)
            {
                // A random number raised to one over the weight orders the pieces as weighted draws without putting back
                FCandidate Candidate;
                Candidate.Pool = Pool;
                Candidate.Piece = Index;
                Candidate.Key = FMath::Pow(FMath::Max(Random.Fraction(), 1.0e-7f), 1.0f / All[Index].Weight);
                Candidate.bFallback = bFallback;
                Pieces.Add(Candidate);
            }
        }
        Pieces.StableSort([](const FCandidate& A, const FCandidate& B) { return A.Key > B.Key; });
        for (const FCandidate& Candidate : Pieces)
        {
            Into.Add(Candidate);
        }
    }

    /** The key of a piece in the counts of a structure */
    uint64 GetCountKey(int32 Pool, int32 Piece)
    {
        return (static_cast<uint64>(static_cast<uint32>(Pool)) << 32) | static_cast<uint32>(Piece);
    }
}

FAssemblyResult FAssembly::Build(const FPieceSet& Set, FStringView StartPool, const FVector& Location, float Yaw,
    const FAssemblyLimits& Limits, uint64 Seed, const FAssemblyAccept& Accept)
{
    FAssemblyResult Result;
    const int32 Start = Set.FindPool(StartPool);
    if (Start == IndexNone)
    {
        FLog::Warning(LogAssembly, "The piece set has no pool named '{}' to start from. Add it, or start from another pool.", StartPool);
        return Result;
    }

    MRandomStream Random(Seed);
    TArray<FRoom> Rooms;
    TArray<TArray<uint8>> Joined;
    TMap<uint64, int32> Counts;
    TArray<FOpen> Queue;
    TArray<FString> Missing;
    const int32 MaxPieces = FMath::Max(Limits.MaxPieces, 1);

    // Keeps Placement of Piece and queues its sockets, but those of a piece that closes an edge
    const auto Place = [&](const FAssemblyPlacement& Placement, const FAssemblyPiece& Piece, const FRoom& Room, bool bGrows)
    {
        const int32 Index = Result.Pieces.Num();
        Result.Pieces.Add(Placement);
        Rooms.Add(Room);
        TArray<uint8> Sockets;
        Sockets.SetNum(Piece.Sockets.Num(), 0);
        if (Placement.ParentSocket != IndexNone)
        {
            Sockets[Placement.ParentSocket] = 1;
        }
        Joined.Add(MoveTemp(Sockets));
        ++Counts.FindOrAdd(GetCountKey(Placement.Pool, Placement.Piece));
        for (int32 Socket = 0; bGrows && Socket < Piece.Sockets.Num(); ++Socket)
        {
            if (Socket != Placement.ParentSocket && !Piece.Sockets[Socket].Pool.IsEmpty())
            {
                FOpen Open;
                Open.Placement = Index;
                Open.Socket = Socket;
                Queue.Add(Open);
            }
        }
    };
    const auto IsFull = [&](const FCandidate& Candidate, const FAssemblyPiece& Piece)
    {
        return Piece.MaxCount > 0 && Counts.FindRef(GetCountKey(Candidate.Pool, Candidate.Piece)) >= Piece.MaxCount;
    };
    const auto IsFree = [&](const FRoom& Room)
    {
        for (const FRoom& Other : Rooms)
        {
            if (Overlap(Room, Other))
            {
                return false;
            }
        }
        return true;
    };

    // The first piece
    TArray<FCandidate> Firsts;
    AddCandidates(Set, Start, false, Random, Firsts);
    for (const FCandidate& Candidate : Firsts)
    {
        const FAssemblyPiece& Piece = Set.Pools[Candidate.Pool].Pieces[Candidate.Piece];
        FAssemblyPlacement First;
        First.Pool = Candidate.Pool;
        First.Piece = Candidate.Piece;
        First.Location = Location;
        First.Yaw = Unwind(Yaw);
        if (!IsFull(Candidate, Piece) && (!Accept || Accept(First, Piece)))
        {
            Place(First, Piece, MakeRoom(Piece, First.Location, First.Yaw), true);
            break;
        }
    }

    // Each open socket in the order it opened, so the structure grows ring by ring from the first piece
    for (int32 Head = 0; Head < Queue.Num() && Result.Pieces.Num() < MaxPieces; ++Head)
    {
        const FOpen Open = Queue[Head];
        const FAssemblyPlacement Parent = Result.Pieces[Open.Placement];
        if (Joined[Open.Placement][Open.Socket] != 0)
        {
            continue;
        }
        const FAssemblySocket& Socket = GetPiece(Set, Parent).Sockets[Open.Socket];
        const int32 Pool = Set.FindPool(Socket.Pool);
        if (Pool == IndexNone)
        {
            Missing.AddUnique(Socket.Pool);
            continue;
        }

        // Below the deepest, the socket's pool comes first and its fallback after; at the deepest, only the fallback
        const bool bAtEdge = Parent.Depth >= Limits.MaxDepth;
        const int32 Fallback = Set.Pools[Pool].Fallback.IsEmpty() ? IndexNone : Set.FindPool(Set.Pools[Pool].Fallback);
        if (!Set.Pools[Pool].Fallback.IsEmpty() && Fallback == IndexNone)
        {
            Missing.AddUnique(Set.Pools[Pool].Fallback);
        }
        TArray<FCandidate> Candidates;
        if (!bAtEdge)
        {
            AddCandidates(Set, Pool, false, Random, Candidates);
        }
        AddCandidates(Set, Fallback, true, Random, Candidates);

        FVector SocketLocation;
        float SocketYaw = 0.0f;
        GetSocketPlace(Set, Parent, Open.Socket, SocketLocation, SocketYaw);
        bool bJoined = false;
        for (int32 Turn = 0; Turn < Candidates.Num() && !bJoined; ++Turn)
        {
            const FCandidate& Candidate = Candidates[Turn];
            const FAssemblyPiece& Piece = Set.Pools[Candidate.Pool].Pieces[Candidate.Piece];
            if (IsFull(Candidate, Piece))
            {
                continue;
            }

            // Its sockets that may join this one, in a random order
            TArray<int32> Matches;
            for (int32 Index = 0; Index < Piece.Sockets.Num(); ++Index)
            {
                if (Piece.Sockets[Index].Name == Socket.Target)
                {
                    Matches.Add(Index);
                }
            }
            for (int32 Index = Matches.Num() - 1; Index > 0; --Index)
            {
                Swap(Matches[Index], Matches[Random.IntInRange(0, Index)]);
            }

            for (const int32 Match : Matches)
            {
                // The new piece turns so that its socket faces the open one, and moves so that the two meet
                const FAssemblySocket& Joining = Piece.Sockets[Match];
                FAssemblyPlacement Child;
                Child.Pool = Candidate.Pool;
                Child.Piece = Candidate.Piece;
                Child.Yaw = Unwind(SocketYaw + 180.0f - Joining.Yaw);
                Child.Location = SocketLocation - TurnAboutUp(Joining.Location, Child.Yaw);
                Child.Depth = Parent.Depth + 1;
                Child.Parent = Open.Placement;
                Child.ParentSocket = Match;
                const FRoom Room = MakeRoom(Piece, Child.Location, Child.Yaw);
                if (IsWithin(Room, Location, Limits.MaxDistance) && IsFree(Room) && (!Accept || Accept(Child, Piece)))
                {
                    Joined[Open.Placement][Open.Socket] = 1;
                    Place(Child, Piece, Room, !bAtEdge);
                    bJoined = true;
                    break;
                }
            }
        }
    }

    for (const FString& Name : Missing)
    {
        FLog::Warning(LogAssembly, "A socket or pool of the piece set names the pool '{}', which the set does not have. Add it, or correct the name.", Name);
    }

    // What nothing joined, for the game to close
    for (int32 Index = 0; Index < Result.Pieces.Num(); ++Index)
    {
        for (int32 Socket = 0; Socket < Joined[Index].Num(); ++Socket)
        {
            if (Joined[Index][Socket] == 0)
            {
                FAssemblyOpenSocket Open;
                Open.Placement = Index;
                Open.Socket = Socket;
                GetSocketPlace(Set, Result.Pieces[Index], Socket, Open.Location, Open.Yaw);
                Result.OpenSockets.Add(Open);
            }
        }
    }
    return Result;
}

TArray<FAssemblyPlacedItem> FAssembly::GetItems(const FPieceSet& Set, const FAssemblyResult& Result)
{
    TArray<FAssemblyPlacedItem> Items;
    for (int32 Index = 0; Index < Result.Pieces.Num(); ++Index)
    {
        const FAssemblyPlacement& Placement = Result.Pieces[Index];
        for (const FAssemblyItem& Item : GetPiece(Set, Placement).Items)
        {
            FAssemblyPlacedItem Placed;
            Placed.Kind = Item.Kind;
            Placed.Location = Placement.Location + TurnAboutUp(Item.Location, Placement.Yaw);
            Placed.Yaw = Unwind(Placement.Yaw + Item.Yaw);
            Placed.Scale = Item.Scale;
            Placed.Placement = Index;
            Items.Add(Placed);
        }
    }
    return Items;
}

const FAssemblyPiece& FAssembly::GetPiece(const FPieceSet& Set, const FAssemblyPlacement& Placement)
{
    return Set.Pools[Placement.Pool].Pieces[Placement.Piece];
}

void FAssembly::GetSocketPlace(const FPieceSet& Set, const FAssemblyPlacement& Placement, int32 Socket, FVector& OutLocation, float& OutYaw)
{
    const FAssemblySocket& Each = GetPiece(Set, Placement).Sockets[Socket];
    OutLocation = Placement.Location + TurnAboutUp(Each.Location, Placement.Yaw);
    OutYaw = Unwind(Placement.Yaw + Each.Yaw);
}

FVector FAssembly::TurnAboutUp(const FVector& Location, float Yaw)
{
    const FVector2 Turned = FVector2(Location.X, Location.Y).Rotated(FMath::DegreesToRadians(Yaw));
    return FVector(Turned.X, Turned.Y, Location.Z);
}

FTransform FAssemblyPlacement::GetTransform() const
{
    FTransform Transform;
    Transform.Location = Location;
    Transform.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::DegreesToRadians(Yaw));
    return Transform;
}
