#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "MeshPartition/Partition/Objects/MMeshPartition.h"

#include <doctest/doctest.h>

// A loader over an empty content folder
class MMeshPartitionTest final
{
public: // Functions
    /** Makes the folder and the loader */
    MMeshPartitionTest()
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
        Registry = MAssetRegistry::Create(Path, Types).StealValue();
        Loader = MakeUnique<MAssetLoader>(*Registry, nullptr);
    }

    /** Deletes the folder */
    ~MMeshPartitionTest() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path); }

    /** A piece at the center for each of Keys */
    [[nodiscard]] static TArray<FMeshPiece> MakePieces(const TArray<uint64>& Keys)
    {
        TArray<FMeshPiece> Pieces;
        for (const uint64 Key : Keys)
        {
            Pieces.Emplace().Key = Key;
        }
        return Pieces;
    }

    /** Makes a box, as large as its piece's number plus Size */
    [[nodiscard]] static FPieceBuild MakeBoxes(float Size)
    {
        return [Size](int32 Piece) { return LMeshesLibrary::MakeBox(Size + static_cast<float>(Piece)); };
    }

    /** How large the shown mesh of piece Index is */
    [[nodiscard]] float GetSize(const MMeshPartition& Partition, int32 Index) const
    {
        return Loader->FindMeshData(Partition.GetMesh(Index))->BoundsMax.Z;
    }

public: // Variables
    /** The content folder */
    FString Path;

    /** What the loader needs */
    MAssetTypeRegistry Types;
    TUniquePtr<MAssetRegistry> Registry;
    TUniquePtr<MAssetLoader> Loader;
};

TEST_CASE("A partition builds only the pieces whose keys change, and frees the meshes it replaces")
{
    const MMeshPartitionTest Test;
    MMeshPartition Partition(nullptr, *Test.Loader);
    CHECK_FALSE(Partition.IsBuilding());
    Partition.SetPieces(MMeshPartitionTest::MakePieces({11, 12, 13}), MMeshPartitionTest::MakeBoxes(100.0f));
    CHECK(Partition.IsBuilding());
    CHECK(Partition.Update().Num() == 3);
    CHECK_FALSE(Partition.IsBuilding());
    CHECK(Partition.GetBuildCount() == 3);
    CHECK(Test.GetSize(Partition, 2) == doctest::Approx(102.0f));

    const FAssetId Old = Partition.GetMesh(1);
    Partition.SetPieces(MMeshPartitionTest::MakePieces({11, 22, 13}), MMeshPartitionTest::MakeBoxes(200.0f));
    const TArray<int32> Changed = Partition.Update();
    REQUIRE(Changed.Num() == 1);
    CHECK(Changed[0] == 1);
    CHECK(Partition.GetBuildCount() == 4);
    CHECK(Test.GetSize(Partition, 0) == doctest::Approx(100.0f));
    CHECK(Test.GetSize(Partition, 1) == doctest::Approx(201.0f));
    CHECK_FALSE(Test.Loader->FindMeshData(Old).IsValid());

    // Fewer pieces let go of the rest
    const FAssetId Last = Partition.GetMesh(2);
    Partition.SetPieces(MMeshPartitionTest::MakePieces({11}), MMeshPartitionTest::MakeBoxes(100.0f));
    CHECK(Partition.Update().IsEmpty());
    CHECK(Partition.Num() == 1);
    CHECK_FALSE(Test.Loader->FindMeshData(Last).IsValid());
}

TEST_CASE("On workers, a piece keeps its old mesh until the new one is ready, and ends at its last key")
{
    const MMeshPartitionTest Test;
    MJobSystem Jobs(4);
    MMeshPartition Partition(&Jobs, *Test.Loader);
    TArray<uint64> Keys;
    for (int32 Index = 0; Index < 40; ++Index)
    {
        Keys.Add(static_cast<uint64>(Index) + 1000);
    }
    Partition.SetPieces(MMeshPartitionTest::MakePieces(Keys), MMeshPartitionTest::MakeBoxes(100.0f));
    Partition.Finish();
    const FAssetId Before = Partition.GetMesh(7);

    // Its key changes faster than it builds
    for (int32 Round = 1; Round <= 20; ++Round)
    {
        Keys[7] = static_cast<uint64>(Round) + 5000;
        Partition.SetPieces(MMeshPartitionTest::MakePieces(Keys), MMeshPartitionTest::MakeBoxes(100.0f + static_cast<float>(Round)));
        (void)Partition.Update();
        CHECK(Test.Loader->FindMeshData(Partition.GetMesh(7)).IsValid());
    }
    Partition.Finish();
    CHECK(Partition.GetMesh(7) != Before);
    CHECK(Test.GetSize(Partition, 7) == doctest::Approx(127.0f));
    CHECK(Partition.GetBuildCount() <= 60);
}
