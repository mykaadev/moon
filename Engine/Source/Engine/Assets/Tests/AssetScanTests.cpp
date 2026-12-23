#include "Assets/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Misc/Library/FSystem.h"

TEST_CASE("The next poll after a scan names each asset that came, went, moved, changed type or is mended, once")
{
    const MTemporaryDirectory Temporary;
    const FAssetId Same = FAssetId::New();
    const FAssetId Gone = FAssetId::New();
    const FAssetId Moved = FAssetId::New();
    const FAssetId Retyped = FAssetId::New();
    const FAssetId Added = FAssetId::New();
    Temporary.WriteAsset("Same.asset", "Texture", Same);
    Temporary.WriteAsset("Gone.asset", "Texture", Gone);
    Temporary.WriteAsset("Moved.asset", "Texture", Moved);
    Temporary.WriteAsset("Retyped.asset", "Texture", Retyped);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get()).StealValue();
    Registry->PollChanges();
    CHECK(Registry->GetChangedAssets().IsEmpty());

    const auto GetPath = [&Temporary](FStringView Name)
    {
        return FPath::Combine(Temporary.GetPath(), Name);
    };
    REQUIRE(FFileSystem::DeleteFile(GetPath("Gone.asset")).IsOk());
    REQUIRE(FFileSystem::Move(GetPath("Moved.asset"), GetPath("New.asset")).IsOk());
    Temporary.WriteAsset("Retyped.asset", "Mesh", Retyped);
    Temporary.WriteAsset("Added.asset", "Texture", Added);
    REQUIRE(Registry->Rescan().IsOk());

    // A second scan before the poll takes nothing away
    REQUIRE(Registry->Rescan().IsOk());
    CHECK(Registry->GetChangedAssets().IsEmpty());
    Registry->PollChanges();
    const TArray<FAssetId> Changed = Registry->GetChangedAssets();
    CHECK(Changed.Num() == 4);
    CHECK_FALSE(Changed.Contains(Same));
    for (const FAssetId Id : {Gone, Moved, Retyped, Added})
    {
        CHECK(Changed.Contains(Id));
    }
    Registry->PollChanges();
    CHECK(Registry->GetChangedAssets().IsEmpty());

    // A scan with problems names what it lost, and the scan after the file is mended names it again
    Temporary.WriteFile("Same.asset", "no head");
    CHECK(Registry->Rescan().IsError());
    Registry->PollChanges();
    CHECK(Registry->GetChangedAssets() == TArray<FAssetId>({Same}));
    Temporary.WriteAsset("Same.asset", "Texture", Same);
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    CHECK(Registry->GetChangedAssets() == TArray<FAssetId>({Same}));
}

TEST_CASE("Whoever did not look for some polls still hears what changed since")
{
    const MTemporaryDirectory Temporary;
    const FAssetId First = FAssetId::New();
    const FAssetId Second = FAssetId::New();
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get()).StealValue();
    const uint64 Start = Registry->GetChangeCount();
    Registry->PollChanges();
    CHECK(Registry->GetChangeCount() == Start);
    CHECK(Registry->GetChangedAssets(Start).IsEmpty());

    Temporary.WriteAsset("First.asset", "Texture", First);
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    const uint64 Between = Registry->GetChangeCount();
    Temporary.WriteAsset("Second.asset", "Texture", Second);
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    Registry->PollChanges();

    // The last poll found nothing, and the ones before are not forgotten
    CHECK(Registry->GetChangedAssets().IsEmpty());
    CHECK(Registry->GetChangedAssets(Start).Num() == 2);
    CHECK(Registry->GetChangedAssets(Start).Contains(First));
    CHECK(Registry->GetChangedAssets(Between) == TArray<FAssetId>({Second}));
    CHECK(Registry->GetChangedAssets(Registry->GetChangeCount()).IsEmpty());

    // One that changes again is new for whoever looked in between
    const uint64 Looked = Registry->GetChangeCount();
    REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Temporary.GetPath(), "First.asset")).IsOk());
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    Registry->PollChanges();
    CHECK(Registry->GetChangedAssets(Looked) == TArray<FAssetId>({First}));
}

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("A changed file names the asset whose own folder holds it, and an asset file also itself")
{
    const MTemporaryDirectory Temporary;
    const FAssetId Scene = FAssetId::New();
    const FAssetId Inner = FAssetId::New();
    const FAssetId Outer = FAssetId::New();
    const FString InnerFile = FString::Format("{}/Rock.asset", Scene);
    const FString EntityFile = FString::Format("{}/__Entities__/Rock.entity", Scene);
    Temporary.WriteAsset("Scene.asset", "Scene", Scene);
    Temporary.WriteAsset("Outer.asset", "Texture", Outer);
    Temporary.WriteAsset(InnerFile, "Texture", Inner);
    Temporary.WriteFile(EntityFile, "1");
    Temporary.WriteFile("Notes.txt", "1");

    // The folder is given with a part that a path of the watcher lacks
    const FString Content = FString::Format("{}/{}/..", Temporary.GetPath(), Scene);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Content, FAssetsTestTypes::Get()).StealValue();
    Registry->WatchFiles();
    Registry->PollChanges();
    const uint64 Scans = Registry->GetScanCount();

    const auto CollectChanged = [&Registry](int32 Files)
    {
        TArray<FAssetId> Changed;
        for (int32 Attempt = 0; Attempt < 100 && Files > 0; ++Attempt)
        {
            Registry->PollSoon();
            Registry->PollChanges();
            Files -= Registry->GetChangedFiles().Num();
            for (const FAssetId Id : Registry->GetChangedAssets())
            {
                Changed.AddUnique(Id);
            }
            FSystem::Sleep(0.02);
        }
        CHECK(Files <= 0);
        return Changed;
    };
    Temporary.WriteFile(EntityFile, "12345");
    CHECK(CollectChanged(1) == TArray<FAssetId>({Scene}));
    Temporary.WriteFile("Notes.txt", "12345");
    CHECK(CollectChanged(1).IsEmpty());
    Temporary.WriteAsset(InnerFile, "Texture", Inner, "other bytes");
    const TArray<FAssetId> Both = CollectChanged(1);
    CHECK(Both.Num() == 2);
    CHECK(Both.Contains(Scene));
    CHECK(Both.Contains(Inner));
    Temporary.WriteFile(EntityFile, "1");
    Temporary.WriteAsset("Outer.asset", "Texture", Outer, "other bytes");
    const TArray<FAssetId> Mixed = CollectChanged(2);
    CHECK(Mixed.Num() == 2);
    CHECK(Mixed.Contains(Scene));
    CHECK(Mixed.Contains(Outer));
    CHECK(Registry->GetScanCount() == Scans);
}

TEST_CASE("An asset that a scan found before the watcher saw its file is named too")
{
    const MTemporaryDirectory Temporary;
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get()).StealValue();
    Registry->WatchFiles();
    const FAssetId Id = FAssetId::New();
    Temporary.WriteAsset("Restored.asset", "Texture", Id);
    REQUIRE(Registry->Rescan().IsOk());

    bool bNamed = false;
    bool bSeen = false;
    for (int32 Attempt = 0; Attempt < 100 && !bSeen; ++Attempt)
    {
        Registry->PollChanges();
        bNamed = bNamed || Registry->GetChangedAssets().Contains(Id);
        bSeen = !Registry->GetChangedFiles().IsEmpty();
        FSystem::Sleep(0.05);
    }
    CHECK(bSeen);
    CHECK(bNamed);
}
#endif
