#include "ProceduralContent/Assembly/Libraries/LAssemblyPrefabsLibrary.h"

#include "ProceduralContent/Assembly/Components/CAssemblySocketComponent.h"
#include "ProceduralContent/Assembly/Libraries/LAssemblyLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

namespace
{
    inline constexpr FLogCategory LogAssembly("Assembly");
}

TArray<FAssemblySocket> LAssemblyPrefabsLibrary::ReadSockets(SPrefabLibrarySubsystem& Prefabs, FAssetId Prefab)
{
    TArray<FAssemblySocket> Sockets;
    MWorld* const World = Prefabs.GetWorld(Prefab);
    const FEntity Root = Prefabs.FindPath(Prefab, "");
    if (World == nullptr || !Root.IsValid())
    {
        return Sockets;
    }

    // A placed piece keeps the scale of its root, so its sockets are as far from the root as here
    FTransform RootPlace = Root.ComputeWorldTransform();
    RootPlace.Scale = FVector::One();
    TArray<FString> Paths;
    World->Each<CAssemblySocketComponent>([&](FEntity Entity, const CAssemblySocketComponent& Marker)
    {
        const FTransform Place = Entity.ComputeWorldTransform().GetRelativeTo(RootPlace);
        const FVector Forward = Place.Rotation.RotateVector(FVector::Forward());
        FAssemblySocket Socket;
        Socket.Name = Marker.Name;
        Socket.Target = Marker.Target;
        Socket.Pool = Marker.Pool;
        Socket.Location = Place.Location;
        Socket.Yaw = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(Forward.Y, Forward.X));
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

FPieceSet LAssemblyPrefabsLibrary::Resolve(const FPieceSet& Set, SPrefabLibrarySubsystem& Prefabs)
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

TArray<FEntity> LAssemblyPrefabsLibrary::Spawn(MWorld& World, SPrefabLibrarySubsystem& Prefabs, const FPieceSet& Set, const FAssemblyResult& Result, FEntity Parent)
{
    TArray<FEntity> Roots;
    for (const FAssemblyPlacement& Placement : Result.Pieces)
    {
        const FAssemblyPiece& Piece = LAssemblyLibrary::GetPiece(Set, Placement);
        if (!Piece.Prefab.IsValid())
        {
            Roots.Add(FEntity());
            continue;
        }
        const TResult<FEntity> Made = Prefabs.Instantiate(World, Piece.Prefab, Parent);
        if (Made.IsError())
        {
            LLogLibrary::Warning(LogAssembly, "The piece '{}' cannot make its prefab: {}", Piece.Name, Made.GetError().Message);
            Roots.Add(FEntity());
            continue;
        }
        const FTransform Place = Placement.GetTransform();
        Made.GetValue().SetWorldPlace(Place.Location, Place.Rotation);
        Roots.Add(Made.GetValue());
    }
    return Roots;
}
