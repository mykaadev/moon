#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "DataFileTestTypes.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("A data file is read once into its struct, and again after it changed")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonDataTest-{}", FGuid::NewGuid()));
    const auto WriteFile = [&Directory](FStringView Name, const FAssetId& Id, FStringView Text)
    {
        FAssetMeta Meta;
        Meta.Id = Id;
        Meta.Type = "Data";
        REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
        REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Directory, Name), Meta, Text).IsOk());
    };
    const FAssetId Id = FAssetId::New();
    const FAssetId Broken = FAssetId::New();
    WriteFile("Iron.asset", Id, "[DataTestItem]\nPrice = 25\nNames = [\"Iron\", \"Ore\"]\n");
    WriteFile("Bad.asset", Broken, "[Other]\nPrice = 25\n");
    MAssetTypeRegistry AssetTypes;
    FAssetsAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    Registry->WatchFiles();

    MSession Session;
    Session.Seed(*Registry);
    SDataLibrarySubsystem& Library = Session.AddSubsystem<SDataLibrarySubsystem>(EFramePhase::BeforeRender);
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
        LSystemLibrary::Sleep(0.01);
        Registry->PollChanges();
    }
    Session.RunPhase(EFramePhase::BeforeRender, 0.016f);
    const FDataTestItem* const Changed = Library.Find<FDataTestItem>(Id);
    REQUIRE(Changed != nullptr);
    CHECK(Changed->Price == 4000);
    CHECK(Changed->Names.IsEmpty());
    Session.Stop();
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A data file that was missing is read once a scan of the content found it, also when no files are watched")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonDataTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    MAssetTypeRegistry AssetTypes;
    FAssetsAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MSession Session;
    Session.Seed(*Registry);
    SDataLibrarySubsystem& Library = Session.AddSubsystem<SDataLibrarySubsystem>(EFramePhase::BeforeRender);
    Session.Start();
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Data";
    CHECK(Library.Find<FDataTestItem>(Meta.Id) == nullptr);

    // The library keeps the failure until the registry says that the asset changed
    REQUIRE(LAssetFileLibrary::Save(LPathLibrary::Combine(Directory, "Iron.asset"), Meta, "[DataTestItem]\nPrice = 25\n").IsOk());
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    Session.RunPhase(EFramePhase::BeforeRender, 0.016f);
    const FDataTestItem* const Item = Library.Find<FDataTestItem>(Meta.Id);
    REQUIRE(Item != nullptr);
    CHECK(Item->Price == 25);
    Session.Stop();
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A data file written again keeps its comment and names the struct it needs when it has none")
{
    MComponentRegistry Types;
    Types.RegisterStruct<FDataTestItem>();
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FDataTestItem>();
    FDataTestItem Item;
    Item.Price = 3;
    const FString Text = LDataFilesLibrary::Write(Struct, &Item, "# Cheap\n# and old\n[DataTestItem]\nPrice = 1\n");
    CHECK(Text == "# Cheap\n# and old\n[DataTestItem]\nPrice = 3\n");
    const TResult<const FStructInfo*> Found = LDataFilesLibrary::FindStruct(Types, Text, "Iron");
    REQUIRE(Found.IsOk());
    CHECK(*Found == &Struct);
    CHECK(LDataFilesLibrary::FindStruct(Types, "[Other]\n", "Iron").GetError().Message.Contains("[DataTestItem]"));
}
