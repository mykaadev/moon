#include "Assets/Library/FCook.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImages.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FGltfFile.h"
#include "Transactions/MTransactions.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A project folder with one model, Tile.glb: a square painted with a 64x64 image
class FCookTest final
{
public: // Functions
    FCookTest()
    {
        static constexpr uint8 Tile[] = {
#embed "Data/Tile.glb"
        };
        REQUIRE(FFileSystem::CreateDirectories(Content).IsOk());
        REQUIRE(FFileSystem::WriteBinaryFile(Model, Tile).IsOk());
        WriteMeta("");
    }

    ~FCookTest() { (void)FFileSystem::DeleteDirectoryRecursively(Project); }

    FCookTest(const FCookTest&) = delete;
    FCookTest& operator=(const FCookTest&) = delete;

    /** Writes the model's .meta file, with Extra after its asset section, and indexes the folder again */
    void WriteMeta(FStringView Extra)
    {
        REQUIRE(FFileSystem::WriteTextFile(FString::Format("{}.meta", Model), FString::Format("[Asset]\nId = \"{}\"\nType = \"Mesh\"\n{}", Id, Extra)).IsOk());
        Registry = MAssetRegistry::Create(Content).StealValue();
    }

public: // Variables
    /** The project, its content folder and the model in it */
    FString Project = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid()));
    FString Content = FPath::Combine(Project, "Content");
    FString Model = FPath::Combine(Content, "Tile.glb");

    /** The model's id */
    FAssetId Id = FAssetId::New();

    /** The index of the content folder */
    TUniquePtr<MAssetRegistry> Registry;

    /** No workers: every job runs at once */
    MJobSystem Jobs{0};
};

TEST_SUITE("Cook")
{
    TEST_CASE("BC7 encoding makes one block of 16 bytes per 4x4 pixels at every size, the same with or without workers")
    {
        FImage Image{.Width = 64, .Height = 64, .MipCount = 1, .bSrgb = true, .Pixels = {}};
        Image.Pixels.SetNum(64 * 64 * 4);
        for (int32 Index = 0; Index < Image.Pixels.Num(); ++Index)
        {
            Image.Pixels[Index] = static_cast<uint8>(Index * 7);
        }
        REQUIRE(FImages::MakeMips(Image).IsOk());
        MJobSystem None(0);
        MJobSystem Two(2);
        const TResult<FImage> Encoded = FCook::EncodeBc7(Image, None);
        REQUIRE(Encoded.IsOk());
        CHECK(Encoded->Format == EImageFormat::Bc7);
        CHECK(Encoded->bSrgb);
        CHECK(Encoded->MipCount == 7);
        CHECK(Encoded->Pixels.Num() == FImages::GetByteCount(64, 64, 7, EImageFormat::Bc7));
        CHECK(Encoded->Pixels.Num() == (256 + 64 + 16 + 4 + 1 + 1 + 1) * 16);
        const TResult<FImage> OnWorkers = FCook::EncodeBc7(Image, Two);
        REQUIRE(OnWorkers.IsOk());
        CHECK(OnWorkers->Pixels == Encoded->Pixels);

        // Sizes that are not a whole number of blocks still take a whole block; blocks are refused
        FImage Odd{.Width = 6, .Height = 2, .MipCount = 1, .Pixels = {}};
        Odd.Pixels.SetNum(6 * 2 * 4);
        CHECK(FCook::EncodeBc7(Odd, None)->Pixels.Num() == 2 * 16);
        CHECK(FCook::EncodeBc7(*Encoded, None).IsError());
        Odd.Pixels.SetNum(3);
        CHECK(FCook::EncodeBc7(Odd, None).IsError());
    }

    TEST_CASE("A cooked model loads as from its source with its images in blocks, and a change to it or its .meta file cooks again")
    {
        FCookTest Test;
        const FString Directory = FCookedFile::GetDirectory(Test.Content);
        const TResult<FCook::FReport> First = FCook::CookModel(Test.Model, Directory, Test.Jobs);
        REQUIRE(First.IsOk());
        CHECK_FALSE(First->bWasCooked);
        CHECK(First->SourceBytes > 0);
        CHECK(First->CookedBytes > 0);
        CHECK(FCook::Describe(*First).StartsWith("Tile.glb: "));
        CHECK(FCook::CookModel(Test.Model, Directory, Test.Jobs)->bWasCooked);

        // A load takes the cooked data, which matches the source's, and the compressed image
        MAssetLoader Loader(*Test.Registry, nullptr);
        const TResult<TSharedPtr<const FMeshData>> Loaded = Loader.LoadMeshData(Test.Id, true);
        REQUIRE(Loaded.IsOk());
        CHECK(Loader.GetDerivedHits() == 1);
        CHECK(Loader.GetDerivedMisses() == 0);
        const TResult<FMeshData> Source = FGltfFile::Load(Test.Model);
        REQUIRE(Source.IsOk());
        CHECK(FCookedFile::WriteMesh(**Loaded, 1) == FCookedFile::WriteMesh(Source.GetValue(), 1));
        const TOptional<TArray<FImage>> Images = Loader.TakeImages(Test.Id);
        REQUIRE(Images.IsSet());
        REQUIRE(Images->Num() == 1);
        CHECK((*Images)[0].Format == EImageFormat::Bc7);
        CHECK((*Images)[0].bSrgb);
        CHECK((*Images)[0].MipCount == 7);

        // A changed .meta file is another key: the load reads the source until it is cooked again
        Test.WriteMeta("# changed\n");
        MAssetLoader Changed(*Test.Registry, nullptr);
        REQUIRE(Changed.LoadMeshData(Test.Id).IsOk());
        CHECK(Changed.GetDerivedMisses() == 1);
        CHECK_FALSE(FCook::CookModel(Test.Model, Directory, Test.Jobs)->bWasCooked);
    }

    TEST_CASE("asset.cook cooks one model or every model of the project")
    {
        FCookTest Test;
        const TUniquePtr<MWorld> World = MWorld::Create();
        const MComponentRegistry Types;
        MTransactions Transactions(*World, Types);
        MCommands Commands(Transactions);
        FAssetCommands::Register(Commands, {.Assets = Test.Registry.Get(), .Scene = nullptr, .Types = nullptr, .ProjectFile = {}, .CanEdit = {}, .OnChanged = {}});
        const TResult<FCommandResult> All = Commands.RunLine("asset.cook", EChangeSource::Console);
        REQUIRE(All.IsOk());
        CHECK(All->Message.StartsWith("Cooked 1 of 1 models"));
        const TResult<FCommandResult> One = Commands.RunLine("asset.cook --asset=Tile.glb", EChangeSource::Console);
        REQUIRE(One.IsOk());
        CHECK(One->Message.Contains("already cooked"));
        CHECK(Commands.RunLine("asset.cook --asset=Missing.glb", EChangeSource::Console).IsError());
    }
}
