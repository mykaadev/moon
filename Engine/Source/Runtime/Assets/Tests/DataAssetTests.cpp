#include "AssetsTestHelpers.h"
#include "Assets/MDataAsset.h"

TEST_CASE("A data asset reads nested values by dotted key")
{
    const MTemporaryDirectory Temporary;
    const FAssetId ShipId = FAssetId::New();
    Temporary.WriteFile("Game.toml", FString::Format("Title = \"Moon Miner\"\n"
                                                     "[Sprites]\nShip = \"{}\"\n"
                                                     "[Tuning]\nSpeed = 900\nDrag = 0.6\nDebug = true\n",
                                         ShipId));

    const TResult<MDataAsset> Data = MDataAsset::Load(FPath::Combine(Temporary.GetPath(), "Game.toml"));
    REQUIRE(Data.IsOk());
    CHECK(Data->GetString("Title").GetValue() == "Moon Miner");
    CHECK(Data->GetAssetId("Sprites.Ship").GetValue() == ShipId);
    CHECK(Data->GetNumber("Tuning.Speed").GetValue() == doctest::Approx(900.0));
    CHECK(Data->GetNumber("Tuning.Drag").GetValue() == doctest::Approx(0.6));
    CHECK(Data->GetBool("Tuning.Debug").GetValue());
    CHECK(Data->Contains("Tuning.Speed"));
    CHECK_FALSE(Data->Contains("Tuning.Missing"));
}

TEST_CASE("A data asset names the file and the key when a value is missing or wrong")
{
    const MTemporaryDirectory Temporary;
    Temporary.WriteFile("Game.toml", "[Sprites]\nShip = \"not-a-guid\"\n");

    const TResult<MDataAsset> Data = MDataAsset::Load(FPath::Combine(Temporary.GetPath(), "Game.toml"));
    REQUIRE(Data.IsOk());

    const TResult<FAssetId> BadId = Data->GetAssetId("Sprites.Ship");
    REQUIRE(BadId.IsError());
    CHECK(BadId.GetError().Message.Contains("Sprites.Ship"));
    CHECK(BadId.GetError().Message.Contains("Game.toml"));

    const TResult<FAssetId> Missing = Data->GetAssetId("Sprites.Rock");
    REQUIRE(Missing.IsError());
    CHECK(Missing.GetError().Message.Contains("Sprites.Rock"));
}
