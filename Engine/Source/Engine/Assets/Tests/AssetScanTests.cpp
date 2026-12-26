#include "Assets/Registries/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <chrono>
#include <filesystem>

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
        return LPathLibrary::Combine(Temporary.GetPath(), Name);
    };
    REQUIRE(LFileSystemLibrary::DeleteFile(GetPath("Gone.asset")).IsOk());
    REQUIRE(LFileSystemLibrary::Move(GetPath("Moved.asset"), GetPath("New.asset")).IsOk());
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
TEST_CASE("The watcher starts no scan for files that a scan has already seen, and one poll takes in new, changed and deleted ones")
{
    const MTemporaryDirectory Temporary;
    const FAssetId Kept = FAssetId::New();
    const FAssetId Moved = FAssetId::New();
    const FAssetId Gone = FAssetId::New();
    const FAssetId Added = FAssetId::New();
    Temporary.WriteAsset("Kept.asset", "Texture", Kept);
    Temporary.WriteAsset("Moved.asset", "Texture", Moved);
    Temporary.WriteAsset("Gone.asset", "Texture", Gone);
    MJobSystem Jobs(3);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get(), {}, &Jobs).StealValue();
    Registry->WatchFiles();
    Registry->PollChanges();
    const auto WaitForFiles = [&Registry](int32 Files)
    {
        for (int32 Attempt = 0; Attempt < 100 && Files > 0; ++Attempt)
        {
            Registry->PollSoon();
            Registry->PollChanges();
            Files -= Registry->GetChangedFiles().Num();
            LSystemLibrary::Sleep(0.02);
        }
        CHECK(Files <= 0);
    };
    const auto GetPath = [&Temporary](FStringView Name)
    {
        return LPathLibrary::Combine(Temporary.GetPath(), Name);
    };

    // As a command does it: the files, then a scan. A move is two files to the watcher
    Temporary.WriteAsset("Added.asset", "Texture", Added);
    REQUIRE(LFileSystemLibrary::Move(GetPath("Moved.asset"), GetPath("Other.asset")).IsOk());
    REQUIRE(LFileSystemLibrary::DeleteFile(GetPath("Gone.asset")).IsOk());
    REQUIRE(Registry->Rescan().IsOk());
    const uint64 Scans = Registry->GetScanCount();
    WaitForFiles(4);
    CHECK(Registry->GetScanCount() == Scans);
    CHECK(Registry->Num() == 3);

    // As another program does it
    const FAssetId New = FAssetId::New();
    const uint64 Start = Registry->GetChangeCount();
    Temporary.WriteAsset("New.asset", "Texture", New);
    Temporary.WriteAsset("Kept.asset", "Texture", Kept, "other bytes");
    REQUIRE(LFileSystemLibrary::DeleteFile(GetPath("Added.asset")).IsOk());
    WaitForFiles(3);
    CHECK(Registry->GetScanCount() > Scans);
    CHECK(Registry->Num() == 3);
    CHECK(Registry->FindAsset(Added) == nullptr);
    REQUIRE(Registry->FindAsset(New) != nullptr);
    CHECK(Registry->FindAsset(New)->File.EndsWith("New.asset"));
    const TArray<FAssetId> Changed = Registry->GetChangedAssets(Start);
    for (const FAssetId Id : {New, Kept, Added})
    {
        CHECK(Changed.Contains(Id));
    }
    CHECK_FALSE(Changed.Contains(Moved));
}

#endif
