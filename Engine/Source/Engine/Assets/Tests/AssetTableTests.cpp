#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "AssetsTestHelpers.h"
#include "Core/Packing/Libraries/LPackWriterLibrary.h"
#include "Core/Packing/Libraries/LPackedFilesLibrary.h"
#include "Core/Packing/Objects/MPackedFile.h"

TEST_CASE("Each row of a table is an asset of its own, and only a row that changed is named as changed")
{
    const MTemporaryDirectory Temporary;
    MAssetTypeRegistry Types;
    FAssetsAssetTypes::Register(Types);
    const FString Table = LPathLibrary::Combine(Temporary.GetPath(), "Items.asset");
    REQUIRE(LAssetFileLibrary::Create(Table, "DataTable", "").IsOk());
    TArray<FAssetId> Ids;
    for (const FStringView Name : {"Iron", "Gold", "Ice"})
    {
        const TResult<FAssetMeta> Made = LAssetFileLibrary::Create(FString::Format("{}/{}.asset", Table, Name), "Data", FString::Format("[Item]\nTitle = \"{}\"\n", Name));
        REQUIRE(Made.IsOk());
        Ids.Add(Made->Id);
    }
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Temporary.GetPath(), Types).StealValue();
    const FAssetEntry* const Gold = Registry->FindAsset(Ids[1]);
    REQUIRE(Gold != nullptr);
    CHECK(MAssetRegistry::GetDisplayName(*Gold) == "Gold");
    REQUIRE(Registry->FindTable(*Gold) != nullptr);
    CHECK(Registry->GetRows(*Registry->FindTable(*Gold)).Num() == 3);
    CHECK(Registry->Resolve("Items/Gold")->Id == Ids[1]);
    CHECK(*Registry->LoadText(Ids[1], FAssetsAssetTypes::Data) == "[Item]\nTitle = \"Gold\"\n");
    Registry->PollChanges();

    // A change from outside, such as an update from source control
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Table);
    REQUIRE(Text.IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Table, Text->Replace("\"Gold\"", "\"Pure Gold\"")).IsOk());
    REQUIRE(Registry->Rescan().IsOk());
    Registry->PollChanges();
    CHECK(Registry->GetChangedAssets().Contains(Ids[1]));
    CHECK_FALSE(Registry->GetChangedAssets().Contains(Ids[0]));
    CHECK(*Registry->LoadText(Ids[1], FAssetsAssetTypes::Data) == "[Item]\nTitle = \"Pure Gold\"\n");

    // A row that goes and comes back is in its old place, so the file is the same again
    const FString Whole = *LFileSystemLibrary::ReadTextFile(Table);
    const FString Row = FString::Format("{}/Gold.asset", Table);
    const FString Out = LPathLibrary::Combine(Temporary.GetPath(), "Gold.asset");
    REQUIRE(LAssetFileLibrary::Move(Row, Out).IsOk());
    REQUIRE(Registry->Rescan().IsOk());
    REQUIRE(Registry->FindAsset(Ids[1]) != nullptr);
    CHECK(Registry->FindTable(*Registry->FindAsset(Ids[1])) == nullptr);
    REQUIRE(LAssetFileLibrary::Move(Out, Row).IsOk());
    CHECK(*LFileSystemLibrary::ReadTextFile(Table) == Whole);
}

TEST_CASE("A packed game finds the rows of a table, and reads them")
{
    const MTemporaryDirectory Temporary;
    const FString Loose = LPathLibrary::Combine(Temporary.GetPath(), "Loose/Items.asset");
    REQUIRE(LAssetFileLibrary::Create(Loose, "DataTable", "").IsOk());
    const TResult<FAssetMeta> Made = LAssetFileLibrary::Create(LPathLibrary::Combine(Loose, "Gold.asset"), "Data", "[Item]\nPrice = 5\n");
    REQUIRE(Made.IsOk());
    TArray<FPackInput> Inputs;
    FPackInput& Input = Inputs.Emplace();
    Input.Path = "Content/Items.asset";
    Input.Source = Loose;
    const FString Pack = LPathLibrary::Combine(Temporary.GetPath(), "Base.pack");
    REQUIRE(LPackWriterLibrary::Write(Pack, "Base", Inputs, nullptr, nullptr).IsOk());
    TResult<TUniquePtr<MPackedFile>> Opened = MPackedFile::Open(Pack, nullptr);
    REQUIRE(Opened.IsOk());
    const FString Game = LPathLibrary::Combine(Temporary.GetPath(), "Game");
    LPackedFilesLibrary::Mount(TSharedPtr<const MPackedFile>(Opened.StealValue()), Game);

    MAssetTypeRegistry Types;
    FAssetsAssetTypes::Register(Types);
    {
        TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(LPathLibrary::Combine(Game, "Content"), Types);
        REQUIRE(Registry.IsOk());
        CHECK(Registry.GetValue()->Resolve("Items/Gold")->Id == Made->Id);
        CHECK(*Registry.GetValue()->LoadText(Made->Id, FAssetsAssetTypes::Data) == "[Item]\nPrice = 5\n");
    }
    LPackedFilesLibrary::UnmountAll();
}
