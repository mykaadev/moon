#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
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

    /** Makes a ball that is lumpy enough to have simpler copies */
    [[nodiscard]] static FPieceBuild MakeBalls()
    {
        return [](int32) { return LMeshesLibrary::MakeBall(100.0f); };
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

TEST_CASE("Two partitions of the same surface share their meshes")
{
    const MMeshPartitionTest Test;
    TUniquePtr<MMeshPartition> First = MakeUnique<MMeshPartition>(nullptr, *Test.Loader);
    First->SetPieces(MMeshPartitionTest::MakePieces({1, 2}), MMeshPartitionTest::MakeBoxes(100.0f));
    (void)First->Update();
    MMeshPartition Second(nullptr, *Test.Loader);
    Second.SetPieces(MMeshPartitionTest::MakePieces({1, 2}), MMeshPartitionTest::MakeBoxes(100.0f));
    CHECK(Second.Update().Num() == 2);
    CHECK(Second.GetBuildCount() == 0);
    CHECK(Second.GetMesh(0) == First->GetMesh(0));

    // The mesh stays while one of them shows it
    First.Reset();
    CHECK(Test.Loader->FindMeshData(Second.GetMesh(0)).IsValid());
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

TEST_CASE("A piece to draw is cut into clusters, and one to collide with is left as it is")
{
    const MMeshPartitionTest Test;
    for (const EPieceUse Use : {EPieceUse::Draw, EPieceUse::Collide})
    {
        MMeshPartition Partition(nullptr, *Test.Loader, Use);
        Partition.SetPieces(MMeshPartitionTest::MakePieces({static_cast<uint64>(Use) + 70}), MMeshPartitionTest::MakeBalls());
        (void)Partition.Update();
        CHECK(Test.Loader->FindMeshData(Partition.GetMesh(0))->Clusters.IsEmpty() == (Use == EPieceUse::Collide));
    }
}

TEST_CASE("Each piece keeps only the clusters that its views can show")
{
    const MMeshPartitionTest Test;
    MMeshPartition Partition(nullptr, *Test.Loader);
    TArray<FMeshPiece> Pieces = MMeshPartitionTest::MakePieces({1, 2, 3});
    Pieces[1].Origin = FVector(2000.0f, 0.0f, 0.0f);
    Pieces[2].Origin = FVector(900000.0f, 0.0f, 0.0f);
    const auto LookFrom = [&Partition](float X)
    {
        // A pixel covers a centimeter 1000 centimeters away
        Partition.SetViews({FDetailView::Perspective(FVector(X, 0.0f, 0.0f), 0.001f, 1.0f)});
        return Partition.Update();
    };
    FMeshData Whole = LMeshesLibrary::MakeBall(100.0f);
    LMeshClustersLibrary::Cut(Whole, nullptr, true);
    const int32 Last = LMeshClustersLibrary::GetLevelErrors(Whole).Num() - 1;
    REQUIRE(Last > 1);
    const auto CountClusters = [&](int32 Index)
    {
        return Test.Loader->FindMeshData(Partition.GetMesh(Index))->Clusters.Num();
    };
    Partition.SetPieces(Pieces, MMeshPartitionTest::MakeBalls());
    CHECK(LookFrom(0.0f).Num() == 3);
    CHECK(Partition.GetFirstLevel(0) == 0);
    CHECK(Partition.GetFirstLevel(1) > 0);
    CHECK(Partition.GetFirstLevel(1) < Last);
    CHECK(Partition.GetFirstLevel(2) == Last);
    CHECK(CountClusters(0) == Whole.Clusters.Num());
    CHECK(CountClusters(1) < CountClusters(0));
    CHECK(CountClusters(2) < CountClusters(1));
    CHECK_FALSE(Partition.IsBuilding());
    CHECK(LookFrom(0.0f).IsEmpty());

    // Coming near brings the detail back, and with two views the nearest counts
    CHECK(LookFrom(900000.0f).Num() == 3);
    CHECK(Partition.GetFirstLevel(2) == 0);
    Partition.SetViews({FDetailView::Perspective(FVector::Zero(), 0.001f, 1.0f),
        FDetailView::Perspective(Pieces[2].Origin, 0.001f, 1.0f)});
    (void)Partition.Update();
    CHECK(Partition.GetFirstLevel(0) == 0);
    CHECK(Partition.GetFirstLevel(2) == 0);

    // A piece that changes starts from its full mesh, and nothing looking keeps all of it
    (void)LookFrom(0.0f);
    Pieces[2].Key = 33;
    Partition.SetPieces(Pieces, MMeshPartitionTest::MakeBalls());
    CHECK(Partition.GetFirstLevel(2) == 0);
    (void)Partition.Update();
    CHECK(Partition.GetFirstLevel(2) == Last);
    Partition.SetViews({});
    (void)Partition.Update();
    CHECK(Partition.GetFirstLevel(2) == 0);
    CHECK(CountClusters(2) == Whole.Clusters.Num());
}

TEST_CASE("Other materials reach every piece without building its mesh again")
{
    const MMeshPartitionTest Test;
    MMeshPartition Partition(nullptr, *Test.Loader);
    const TArray<FMeshPiece> Pieces = MMeshPartitionTest::MakePieces({1, 2});
    const auto Show = [&](float Roughness, uint64 Key)
    {
        FMeshMaterial Material;
        Material.Roughness = Roughness;
        Partition.SetMaterials({Material}, Key);
        Partition.SetPieces(Pieces, MMeshPartitionTest::MakeBalls());
        return Partition.Update().Num();
    };
    CHECK(Show(0.25f, 5) == 2);
    CHECK(Partition.GetBuildCount() == 2);
    const FAssetId Before = Partition.GetMesh(0);
    const int32 Clusters = Test.Loader->FindMeshData(Before)->Clusters.Num();
    CHECK(Test.Loader->FindMeshData(Before)->Materials[0].Roughness == 0.25f);

    CHECK(Show(0.75f, 6) == 2);
    CHECK(Partition.GetBuildCount() == 2);
    CHECK(Partition.GetMesh(0) != Before);
    CHECK_FALSE(Test.Loader->FindMeshData(Before).IsValid());
    CHECK(Test.Loader->FindMeshData(Partition.GetMesh(0))->Materials[0].Roughness == 0.75f);
    CHECK(Test.Loader->FindMeshData(Partition.GetMesh(0))->Clusters.Num() == Clusters);
    CHECK(Show(0.75f, 6) == 0);
}
