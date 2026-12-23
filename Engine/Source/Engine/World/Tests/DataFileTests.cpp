#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "DataFiles/MDataLibrary.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"
#include "World/MSession.h"
#include "DataFileTestTypes.h"

#include <doctest/doctest.h>

TEST_CASE("A data file is read once into its struct, and again after it changed")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonDataTest-{}", FGuid::NewGuid()));
    const auto WriteFile = [&Directory](FStringView Name, const FAssetId& Id, FStringView Text)
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = "Data";
        REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
        REQUIRE(FAssetFile::Save(FPath::Combine(Directory, Name), Meta, Text).IsOk());
    };
    const FAssetId Id = FAssetId::New();
    const FAssetId Broken = FAssetId::New();
    WriteFile("Iron.asset", Id, "[DataTestItem]\nPrice = 25\nNames = [\"Iron\", \"Ore\"]\n");
    WriteFile("Bad.asset", Broken, "[Other]\nPrice = 25\n");
    MAssetTypes AssetTypes;
    FAssetsAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    Registry->WatchFiles();

    MSession Session;
    Session.Seed(*Registry);
    MDataLibrary& Library = Session.AddSubsystem<MDataLibrary>(EFramePhase::BeforeRender);
    Session.Start();
    const FDataTestItem* const Item = Library.Find<FDataTestItem>(Id);
    REQUIRE(Item != nullptr);
    CHECK(Item->Price == 25);
    CHECK(Item->Names.Num() == 2);
    CHECK(Library.Find<FDataTestItem>(Id) == Item);
    CHECK(Library.Find<FDataTestItem>(Broken) == nullptr);

    // The library forgets what the registry says changed
    WriteFile("Iron.asset", Id, "[DataTestItem]\nPrice = 4000\n");
    for (int32 Try = 0; Try < 500 && !Registry->GetChangedAssets().Contains(Id); ++Try)
    {
        FSystem::Sleep(0.01);
        Registry->PollChanges();
    }
    Session.RunPhase(EFramePhase::BeforeRender, 0.016f);
    const FDataTestItem* const Changed = Library.Find<FDataTestItem>(Id);
    REQUIRE(Changed != nullptr);
    CHECK(Changed->Price == 4000);
    CHECK(Changed->Names.IsEmpty());
    Session.Stop();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A data file that was missing is read once a scan of the content found it, also when no files are watched")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonDataTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    MAssetTypes AssetTypes;
    FAssetsAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MSession Session;
    Session.Seed(*Registry);
    MDataLibrary& Library = Session.AddSubsystem<MDataLibrary>(EFramePhase::BeforeRender);
    Session.Start();
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Data";
    CHECK(Library.Find<FDataTestItem>(Meta.Id) == nullptr);

    // The library keeps the failure until the registry says that the asset changed
    REQUIRE(FAssetFile::Save(FPath::Combine(Directory, "Iron.asset"), Meta, "[DataTestItem]\nPrice = 25\n").IsOk());
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    Session.RunPhase(EFramePhase::BeforeRender, 0.016f);
    const FDataTestItem* const Item = Library.Find<FDataTestItem>(Meta.Id);
    REQUIRE(Item != nullptr);
    CHECK(Item->Price == 25);
    Session.Stop();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A data file written again keeps its comment and names the struct it needs when it has none")
{
    MComponentRegistry Types;
    Types.RegisterStruct<FDataTestItem>();
    const FStructInfo& Struct = FReflection::GetStruct<FDataTestItem>();
    FDataTestItem Item;
    Item.Price = 3;
    const FString Text = FDataFiles::Write(Struct, &Item, "# Cheap\n# and old\n[DataTestItem]\nPrice = 1\n");
    CHECK(Text == "# Cheap\n# and old\n[DataTestItem]\nPrice = 3\n");
    const TResult<const FStructInfo*> Found = FDataFiles::FindStruct(Types, Text, "Iron");
    REQUIRE(Found.IsOk());
    CHECK(*Found == &Struct);
    CHECK(FDataFiles::FindStruct(Types, "[Other]\n", "Iron").GetError().Message.Contains("[DataTestItem]"));
}
