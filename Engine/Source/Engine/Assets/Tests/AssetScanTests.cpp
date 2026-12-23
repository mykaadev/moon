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

#if !ENGINE_BUILD_SHIPPING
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
