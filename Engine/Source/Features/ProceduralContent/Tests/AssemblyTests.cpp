#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "ProceduralContent/Assembly/Components/CAssemblySocketComponent.h"
#include "ProceduralContent/Assembly/Libraries/LAssemblyLibrary.h"
#include "ProceduralContent/Assembly/Libraries/LAssemblyPrefabsLibrary.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

#include <doctest/doctest.h>

namespace
{
    /** A socket named Name at Location facing Yaw degrees, joined by a piece of Pool at its own socket Target */
    FAssemblySocket MakeSocket(FStringView Name, FStringView Target, FStringView Pool, const FVector& Location, float Yaw)
    {
        FAssemblySocket Socket;
        Socket.Name = FString(Name);
        Socket.Target = FString(Target);
        Socket.Pool = FString(Pool);
        Socket.Location = Location;
        Socket.Yaw = Yaw;
        return Socket;
    }

    /** A piece named Name that takes the room from Min to Max */
    FAssemblyPiece MakePiece(FStringView Name, const FVector& Min, const FVector& Max)
    {
        FAssemblyPiece Piece;
        Piece.Name = FString(Name);
        Piece.BoundsMin = Min;
        Piece.BoundsMax = Max;
        return Piece;
    }

    /** Halls 4 m long, crossings 2 m wide, both of the pool "halls", and caps that close a hall's end */
    FPieceSet MakeHalls()
    {
        FAssemblyPiece Hall = MakePiece("Hall", FVector(-200.0f, -100.0f, 0.0f), FVector(200.0f, 100.0f, 300.0f));
        Hall.Sockets.Add(MakeSocket("end", "end", "halls", FVector(200.0f, 0.0f, 0.0f), 0.0f));
        Hall.Sockets.Add(MakeSocket("end", "end", "halls", FVector(-200.0f, 0.0f, 0.0f), 180.0f));
        FAssemblyItem Torch;
        Torch.Kind = "Torch";
        Torch.Location = FVector(0.0f, 100.0f, 200.0f);
        Torch.Yaw = 90.0f;
        Hall.Items.Add(Torch);
        Hall.Weight = 3.0f;

        FAssemblyPiece Crossing = MakePiece("Crossing", FVector(-100.0f, -100.0f, 0.0f), FVector(100.0f, 100.0f, 300.0f));
        for (int32 Side = 0; Side < 4; ++Side)
        {
            const float Yaw = 90.0f * static_cast<float>(Side);
            Crossing.Sockets.Add(MakeSocket("end", "end", "halls", LAssemblyLibrary::TurnAboutUp(FVector(100.0f, 0.0f, 0.0f), Yaw), Yaw));
        }

        FAssemblyPiece Cap = MakePiece("Cap", FVector(-50.0f, -100.0f, 0.0f), FVector(0.0f, 100.0f, 300.0f));
        Cap.Sockets.Add(MakeSocket("end", "", "", FVector(-50.0f, 0.0f, 0.0f), 180.0f));

        FPiecePool Halls;
        Halls.Name = "halls";
        Halls.Fallback = "caps";
        Halls.Pieces.Add(Hall);
        Halls.Pieces.Add(Crossing);
        FPiecePool Caps;
        Caps.Name = "caps";
        Caps.Pieces.Add(Cap);

        FPieceSet Set;
        Set.Pools.Add(Halls);
        Set.Pools.Add(Caps);
        return Set;
    }

    /** The box on the world's axes that the placed piece takes, its turn being a quarter turn */
    void GetBox(const FPieceSet& Set, const FAssemblyPlacement& Placement, FVector2& OutLow, FVector2& OutHigh)
    {
        const FAssemblyPiece& Piece = LAssemblyLibrary::GetPiece(Set, Placement);
        const FVector A = Placement.Location + LAssemblyLibrary::TurnAboutUp(Piece.BoundsMin, Placement.Yaw);
        const FVector B = Placement.Location + LAssemblyLibrary::TurnAboutUp(Piece.BoundsMax, Placement.Yaw);
        OutLow = FVector2(LMathLibrary::Min(A.X, B.X), LMathLibrary::Min(A.Y, B.Y));
        OutHigh = FVector2(LMathLibrary::Max(A.X, B.X), LMathLibrary::Max(A.Y, B.Y));
    }

    /** True when no two placed pieces of Result overlap by more than touching */
    bool NoneOverlap(const FPieceSet& Set, const FAssemblyResult& Result)
    {
        for (int32 A = 0; A < Result.Pieces.Num(); ++A)
        {
            for (int32 B = A + 1; B < Result.Pieces.Num(); ++B)
            {
                FVector2 LowA, HighA, LowB, HighB;
                GetBox(Set, Result.Pieces[A], LowA, HighA);
                GetBox(Set, Result.Pieces[B], LowB, HighB);
                if (LowA.X < HighB.X - 2.0f && LowB.X < HighA.X - 2.0f && LowA.Y < HighB.Y - 2.0f && LowB.Y < HighA.Y - 2.0f)
                {
                    return false;
                }
            }
        }
        return true;
    }

    /** True when Child's joining socket meets a socket of its parent, facing it */
    bool MeetsParent(const FPieceSet& Set, const FAssemblyResult& Result, const FAssemblyPlacement& Child)
    {
        FVector Location;
        float Yaw = 0.0f;
        LAssemblyLibrary::GetSocketPlace(Set, Child, Child.ParentSocket, Location, Yaw);
        const FAssemblyPlacement& Parent = Result.Pieces[Child.Parent];
        for (int32 Socket = 0; Socket < LAssemblyLibrary::GetPiece(Set, Parent).Sockets.Num(); ++Socket)
        {
            FVector ParentLocation;
            float ParentYaw = 0.0f;
            LAssemblyLibrary::GetSocketPlace(Set, Parent, Socket, ParentLocation, ParentYaw);
            const FVector2 Facing = FVector2::FromAngle(LMathLibrary::DegreesToRadians(Yaw));
            const FVector2 ParentFacing = FVector2::FromAngle(LMathLibrary::DegreesToRadians(ParentYaw));
            if ((ParentLocation - Location).Length() < 0.1f && FVector2::DotProduct(Facing, ParentFacing) < -0.999f)
            {
                return true;
            }
        }
        return false;
    }
}

TEST_CASE("An assembly joins pieces at matching sockets, never overlapping, and closes its edge with the fallback pool")
{
    const FPieceSet Set = MakeHalls();
    FAssemblyLimits Limits;
    Limits.MaxDepth = 3;
    const FAssemblyResult Result = LAssemblyLibrary::Build(Set, "halls", FVector(1000.0f, 0.0f, 50.0f), 0.0f, Limits, 12);
    REQUIRE(Result.Pieces.Num() > 4);
    CHECK(Result.Pieces[0].Location == FVector(1000.0f, 0.0f, 50.0f));
    CHECK(Result.Pieces[0].Parent == IndexNone);
    CHECK(NoneOverlap(Set, Result));
    for (int32 Index = 1; Index < Result.Pieces.Num(); ++Index)
    {
        const FAssemblyPlacement& Piece = Result.Pieces[Index];
        REQUIRE(Piece.Depth <= Limits.MaxDepth + 1);
        REQUIRE(Piece.Depth == Result.Pieces[Piece.Parent].Depth + 1);
        REQUIRE(MeetsParent(Set, Result, Piece));
        REQUIRE(Piece.Location.Z == 50.0f);

        // Past the deepest, only the fallback pool closes the halls
        if (Piece.Depth > Limits.MaxDepth)
        {
            REQUIRE(Set.Pools[Piece.Pool].Name == "caps");
        }
    }

    // The same seed makes the same structure
    const FAssemblyResult Again = LAssemblyLibrary::Build(Set, "halls", FVector(1000.0f, 0.0f, 50.0f), 0.0f, Limits, 12);
    REQUIRE(Again.Pieces.Num() == Result.Pieces.Num());
    CHECK(Again.Pieces.Last().Location == Result.Pieces.Last().Location);
}

TEST_CASE("An assembly keeps to its piece count, its distance and each piece's most, and leaves the rest open")
{
    FPieceSet Set = MakeHalls();
    Set.Pools[0].Pieces[1].MaxCount = 1;
    FAssemblyLimits Limits;
    Limits.MaxDepth = 20;
    Limits.MaxPieces = 7;
    const FAssemblyResult Few = LAssemblyLibrary::Build(Set, "halls", FVector::Zero(), 90.0f, Limits, 3);
    CHECK(Few.Pieces.Num() == 7);
    CHECK_FALSE(Few.OpenSockets.IsEmpty());
    int32 Crossings = 0;
    for (const FAssemblyPlacement& Piece : Few.Pieces)
    {
        Crossings += LAssemblyLibrary::GetPiece(Set, Piece).Name == "Crossing" ? 1 : 0;
    }
    CHECK(Crossings <= 1);

    Limits.MaxPieces = 500;
    Limits.MaxDistance = 1500.0f;
    const FAssemblyResult Near = LAssemblyLibrary::Build(Set, "halls", FVector::Zero(), 0.0f, Limits, 3);
    for (const FAssemblyPlacement& Piece : Near.Pieces)
    {
        FVector2 Low, High;
        GetBox(Set, Piece, Low, High);
        REQUIRE(LMathLibrary::Max(LMathLibrary::Abs(Low.X), LMathLibrary::Abs(High.X)) <= 1500.0f + 2.0f);
        REQUIRE(LMathLibrary::Max(LMathLibrary::Abs(Low.Y), LMathLibrary::Abs(High.Y)) <= 1500.0f + 2.0f);
    }
    CHECK(NoneOverlap(Set, Near));
}

TEST_CASE("At depth 0 the start piece is closed by the fallback, and a refusal leaves its sockets open")
{
    const FPieceSet Set = MakeHalls();
    FAssemblyLimits Limits;
    Limits.MaxDepth = 0;
    const FAssemblyResult Closed = LAssemblyLibrary::Build(Set, "halls", FVector::Zero(), 0.0f, Limits, 8);
    const int32 Sockets = LAssemblyLibrary::GetPiece(Set, Closed.Pieces[0]).Sockets.Num();
    CHECK(Closed.Pieces.Num() == Sockets + 1);
    CHECK(Closed.OpenSockets.IsEmpty());

    const FAssemblyAccept OnlyFirst = [](const FAssemblyPlacement& Placement, const FAssemblyPiece&) { return Placement.Parent == IndexNone; };
    const FAssemblyResult Alone = LAssemblyLibrary::Build(Set, "halls", FVector::Zero(), 0.0f, Limits, 8, OnlyFirst);
    REQUIRE(Alone.Pieces.Num() == 1);
    CHECK(Alone.OpenSockets.Num() == LAssemblyLibrary::GetPiece(Set, Alone.Pieces[0]).Sockets.Num());
    CHECK(LAssemblyLibrary::Build(Set, "towers", FVector::Zero(), 0.0f, Limits, 8).Pieces.IsEmpty());
}

TEST_CASE("A socket tries its pool before the fallback, each in the order that the seed draws")
{
    FPieceSet Set;
    for (const FStringView Name : {"start", "abc", "xyz"})
    {
        FPiecePool Pool;
        Pool.Name = FString(Name);
        Set.Pools.Add(Pool);
    }
    Set.Pools[1].Fallback = "xyz";
    FAssemblyPiece Start = MakePiece("Start", FVector(-100.0f, -100.0f, 0.0f), FVector(100.0f, 100.0f, 300.0f));
    Start.Sockets.Add(MakeSocket("end", "end", "abc", FVector(100.0f, 0.0f, 0.0f), 0.0f));
    Set.Pools[0].Pieces.Add(Start);
    for (const FStringView Name : {"A", "B", "C", "X", "Y", "Z"})
    {
        FAssemblyPiece Piece = MakePiece(Name, FVector(0.0f, -100.0f, 0.0f), FVector(200.0f, 100.0f, 300.0f));
        Piece.Sockets.Add(MakeSocket("end", "", "", FVector::Zero(), 180.0f));
        Set.Pools[Name < "X" ? 1 : 2].Pieces.Add(Piece);
    }

    // Refusing every piece shows them all. The order never changes, as every structure made from a seed would with it
    FString Tried;
    const FAssemblyAccept OnlyFirst = [&Tried](const FAssemblyPlacement& Placement, const FAssemblyPiece& Piece)
    {
        Tried.Append(Piece.Name);
        return Placement.Parent == IndexNone;
    };
    const FAssemblyResult Result = LAssemblyLibrary::Build(Set, "start", FVector::Zero(), 0.0f, FAssemblyLimits(), 2, OnlyFirst);
    CHECK(Tried == "StartCABZYX");
    CHECK(Result.OpenSockets.Num() == 1);
}

TEST_CASE("The items of placed pieces turn and move with their piece")
{
    FPieceSet Set = MakeHalls();
    Set.Pools[0].Pieces[1].Weight = 0.0f;
    FAssemblyLimits Limits;
    Limits.MaxDepth = 0;
    const FAssemblyResult Result = LAssemblyLibrary::Build(Set, "halls", FVector(100.0f, 0.0f, 0.0f), 90.0f, Limits, 1);
    const TArray<FAssemblyPlacedItem> Items = LAssemblyLibrary::GetItems(Set, Result);
    REQUIRE(Items.Num() == 1);
    CHECK(Items[0].Kind == "Torch");
    CHECK(Items[0].Location.X == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(Items[0].Location.Y == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(Items[0].Location.Z == 200.0f);
    CHECK(Items[0].Yaw == doctest::Approx(180.0f));
    CHECK(Result.Pieces[0].GetTransform().TransformPosition(FVector(0.0f, 100.0f, 200.0f)).X == doctest::Approx(0.0f).epsilon(0.001));
}

TEST_CASE("A piece made of a prefab takes its sockets from the prefab's socket entities, and spawns at its place")
{
    // A prefab with a scaled root and two sockets, one in front facing forward and one at the right facing right
    MComponentRegistry Types;
    Types.Register<CAssemblySocketComponent>();
    const FString Content = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    const FAssetId PrefabId = FAssetId::New();
    {
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const FEntity Root = Source->CreateEntity("Room");
        Root.SetId(FEntityId::New());
        CTransformComponent RootTransform;
        RootTransform.Local.Scale = FVector(2.0f, 3.0f, 1.0f);
        Root.AddComponent(RootTransform);
        const auto AddSocket = [&](FStringView Name, const FVector& Location, float Yaw)
        {
            const FEntity Socket = Source->CreateEntity(Name);
            Socket.SetId(FEntityId::New());
            CTransformComponent Transform;
            Transform.Local.Location = Location;
            Transform.Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::DegreesToRadians(Yaw));
            Socket.AddComponent(Transform);
            CAssemblySocketComponent Marker;
            Marker.Name = "door";
            Marker.Target = FString(Name);
            Socket.AddComponent(Marker);
            REQUIRE(Socket.SetParent(Root));
            return Socket;
        };
        const FEntity Front = AddSocket("A Front", FVector(150.0f, 0.0f, 0.0f), 0.0f);
        const FEntity Side = AddSocket("B Side", FVector(0.0f, 100.0f, 0.0f), 90.0f);
        const FString Objects[] = {LSceneLibrary::WriteObject(Root, Types), LSceneLibrary::WriteObject(Front, Types), LSceneLibrary::WriteObject(Side, Types)};
        REQUIRE(LSceneLibrary::CreateFile(LPathLibrary::Combine(Content, "Room.asset"), FWorldAssetTypes::Prefab, Content, Objects, PrefabId).IsOk());
    }
    TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(Content, FTestRegistries::GetLinked().GetRegistry<MAssetTypeRegistry>());
    REQUIRE(Assets.IsOk());
    const TUniquePtr<MAssetRegistry> Registry = Assets.StealValue();
    {
        MSession Session;
        Session.Seed(*Registry);
        Session.Seed(Types);
        SPrefabLibrarySubsystem& Prefabs = Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
        Session.Start();

        const TArray<FAssemblySocket> Sockets = LAssemblyPrefabsLibrary::ReadSockets(Prefabs, PrefabId);
        REQUIRE(Sockets.Num() == 2);
        const FAssemblySocket* const Front = Sockets.FindByPredicate([](const FAssemblySocket& Each) { return Each.Target == "A Front"; });
        const FAssemblySocket* const Side = Sockets.FindByPredicate([](const FAssemblySocket& Each) { return Each.Target == "B Side"; });
        REQUIRE(Front != nullptr);
        REQUIRE(Side != nullptr);
        CHECK(Front->Name == "door");
        CHECK(Front->Location.X == doctest::Approx(300.0f));
        CHECK(Front->Yaw == doctest::Approx(0.0f));
        CHECK(Side->Location.Y == doctest::Approx(300.0f));
        CHECK(Side->Yaw == doctest::Approx(90.0f));
        CHECK(LAssemblyPrefabsLibrary::ReadSockets(Prefabs, PrefabId)[0].Target == Sockets[0].Target);

        FAssemblyPiece Room = MakePiece("Room", FVector(-300.0f, -300.0f, 0.0f), FVector(300.0f, 300.0f, 300.0f));
        Room.Prefab = PrefabId;
        FPiecePool Rooms;
        Rooms.Name = "rooms";
        Rooms.Pieces.Add(Room);
        FPieceSet Set;
        Set.Pools.Add(Rooms);
        const FPieceSet Resolved = LAssemblyPrefabsLibrary::Resolve(Set, Prefabs);
        CHECK(Resolved.Pools[0].Pieces[0].Sockets.Num() == 2);

        const FAssemblyResult Result = LAssemblyLibrary::Build(Resolved, "rooms", FVector(500.0f, 0.0f, 0.0f), 90.0f, FAssemblyLimits(), 1);
        REQUIRE(Result.Pieces.Num() == 1);
        const TUniquePtr<MWorld> World = MWorld::Create(&Types);
        const TArray<FEntity> Made = LAssemblyPrefabsLibrary::Spawn(*World, Prefabs, Resolved, Result);
        REQUIRE(Made.Num() == 1);
        REQUIRE(Made[0].IsValid());
        const FTransform Place = Made[0].ComputeWorldTransform();
        CHECK(Place.Location.X == doctest::Approx(500.0f));
        CHECK(Place.Scale.Y == doctest::Approx(3.0f));
        CHECK(Place.Rotation.RotateVector(FVector::Forward()).Y == doctest::Approx(1.0f));
    }
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Content);
}
