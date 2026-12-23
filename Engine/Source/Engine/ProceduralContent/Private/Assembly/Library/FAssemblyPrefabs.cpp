#include "Assembly/Library/FAssemblyPrefabs.h"

#include "Assembly/Components/AssemblyComponents.h"
#include "Assembly/Library/FAssembly.h"
#include "Prefabs/MPrefabLibrary.h"
#include "World/MWorld.h"

namespace
{
    inline constexpr FLogCategory LogAssembly("Assembly");
}

TArray<FAssemblySocket> FAssemblyPrefabs::ReadSockets(MPrefabLibrary& Prefabs, FAssetId Prefab)
{
    TArray<FAssemblySocket> Sockets;
    MWorld* const World = Prefabs.GetWorld(Prefab);
    const MEntity Root = Prefabs.FindPath(Prefab, "");
    if (World == nullptr || !Root.IsValid())
    {
        return Sockets;
    }

    // A placed piece keeps the scale of its root, so its sockets are as far from the root as here
    FTransform RootPlace = Root.ComputeWorldTransform();
    RootPlace.Scale = FVector::One();
    TArray<FString> Paths;
    World->Each<FAssemblySocketComponent>([&](MEntity Entity, const FAssemblySocketComponent& Marker)
    {
        const FTransform Place = Entity.ComputeWorldTransform().GetRelativeTo(RootPlace);
        const FVector Forward = Place.Rotation.RotateVector(FVector::Forward());
        FAssemblySocket Socket;
        Socket.Name = Marker.Name;
        Socket.Target = Marker.Target;
        Socket.Pool = Marker.Pool;
        Socket.Location = Place.Location;
        Socket.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
        Sockets.Add(Socket);
        Paths.Add(Prefabs.GetPathOf(Prefab, Entity));
    });

    // The world keeps no order of its own, so the paths give one that stays the same
    TArray<int32> Order;
    for (int32 Index = 0; Index < Sockets.Num(); ++Index)
    {
        Order.Add(Index);
    }
    Order.StableSort([&Paths](int32 A, int32 B) { return Paths[A] < Paths[B]; });
    TArray<FAssemblySocket> Sorted;
    for (const int32 Index : Order)
    {
        Sorted.Add(Sockets[Index]);
    }
    return Sorted;
}

FPieceSet FAssemblyPrefabs::Resolve(const FPieceSet& Set, MPrefabLibrary& Prefabs)
{
    FPieceSet Resolved = Set;
    for (FPiecePool& Pool : Resolved.Pools)
    {
        for (FAssemblyPiece& Piece : Pool.Pieces)
        {
            if (Piece.Sockets.IsEmpty() && Piece.Prefab.IsValid())
            {
                Piece.Sockets = ReadSockets(Prefabs, Piece.Prefab);
            }
        }
    }
    return Resolved;
}

TArray<MEntity> FAssemblyPrefabs::Spawn(MWorld& World, MPrefabLibrary& Prefabs, const FPieceSet& Set, const FAssemblyResult& Result, MEntity Parent)
{
    TArray<MEntity> Roots;
    for (const FAssemblyPlacement& Placement : Result.Pieces)
    {
        const FAssemblyPiece& Piece = FAssembly::GetPiece(Set, Placement);
        if (!Piece.Prefab.IsValid())
        {
            Roots.Add(MEntity());
            continue;
        }
        const TResult<MEntity> Made = Prefabs.Instantiate(World, Piece.Prefab, Parent);
        if (Made.IsError())
        {
            FLog::Warning(LogAssembly, "The piece '{}' cannot make its prefab: {}", Piece.Name, Made.GetError().Message);
            Roots.Add(MEntity());
            continue;
        }
        const FTransform Place = Placement.GetTransform();
        Made.GetValue().SetWorldPlace(Place.Location, Place.Rotation);
        Roots.Add(Made.GetValue());
    }
    return Roots;
}
