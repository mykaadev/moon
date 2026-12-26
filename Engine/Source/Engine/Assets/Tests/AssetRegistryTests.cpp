#include "AssetRegistryTestTypes.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("The asset registry reports an asset removed and restored under the same id")
{
    const MTemporaryDirectory Temporary;
    const FAssetId Id = FAssetId::New();
    Temporary.WriteAsset("Sound.asset", "Texture", Id, "first image");
    TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Created.IsOk());
    MAssetRegistry& Registry = *Created.GetValue();
    Registry.WatchFiles();
    const auto ReportsId = [&Registry, Id]()
    {
        for (int32 Attempt = 0; Attempt < 100; ++Attempt)
        {
            Registry.PollChanges();
            if (Registry.GetChangedAssets().Contains(Id))
            {
                return true;
            }
            LSystemLibrary::Sleep(0.05);
        }
        return false;
    };

    REQUIRE(LFileSystemLibrary::DeleteFile(LPathLibrary::Combine(Temporary.GetPath(), "Sound.asset")).IsOk());
    REQUIRE(ReportsId());
    CHECK(Registry.FindAsset(Id) == nullptr);
    Temporary.WriteAsset("Sound.asset", "Texture", Id, "restored image");
    REQUIRE(ReportsId());
    CHECK(Registry.FindAsset(Id) != nullptr);

    const FString Original = LPathLibrary::Combine(Temporary.GetPath(), "Sound.asset");
    const FString Moved = LPathLibrary::Combine(Temporary.GetPath(), "Moved.asset");
    REQUIRE(LFileSystemLibrary::Move(Original, Moved).IsOk());
    REQUIRE(ReportsId());
    REQUIRE(Registry.FindAsset(Id) != nullptr);
    CHECK(Registry.FindAsset(Id)->File.EndsWith("Moved.asset"));
}

#endif

TEST_CASE("An asset file of a type no module loads saves back byte for byte, and the scan keeps its asset")
{
    const MTemporaryDirectory Temporary;
    const FString Text = FString::Format("[Asset]\nId = \"{}\"\nType = \"Hologram\"\n#~ data\nbytes", FAssetId::New());
    Temporary.WriteFile("Ghost.asset", Text);
    const FString MetaPath = LPathLibrary::Combine(Temporary.GetPath(), "Ghost.asset");

    const TResult<FAssetMeta> Loaded = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Type == "Hologram");
    REQUIRE(LAssetFileLibrary::SaveMeta(MetaPath, *Loaded).IsOk());
    const TResult<FString> Saved = LFileSystemLibrary::ReadTextFile(MetaPath);
    REQUIRE(Saved.IsOk());
    CHECK(*Saved == Text);

    const TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    REQUIRE(Registry.GetValue()->Num() == 1);
    const FAssetEntry* const Ghost = Registry.GetValue()->FindAsset(Loaded->Id);
    REQUIRE(Ghost != nullptr);
    CHECK(Ghost->Type == FName::FromRuntime("Hologram"));
    CHECK(Registry.GetValue()->GetNoun(Ghost->Type) == "hologram");
    REQUIRE(Registry.GetValue()->Rescan().IsOk());
    CHECK(Registry.GetValue()->FindAsset(Loaded->Id)->Type == FName::FromRuntime("Hologram"));
}

TEST_CASE("The registry finds assets by id, also after a move")
{
    const MTemporaryDirectory Temporary;
    const FAssetId ShipId = FAssetId::New();
    Temporary.WriteAsset("Sprites/Ship.asset", "Texture", ShipId, "image bytes");
    Temporary.WriteFile("README.md", "not an asset");

    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    CHECK(Registry.GetValue()->Num() == 1);
    const FAssetEntry* const Ship = Registry.GetValue()->FindAsset(ShipId);
    REQUIRE(Ship != nullptr);
    CHECK(Ship->Type == FAssetsAssetTypes::Texture);
    CHECK(Ship->File.EndsWith("Sprites/Ship.asset"));

    // Moving the file keeps the id
    Temporary.WriteAsset("Moved/Hero.asset", "Texture", ShipId, "image bytes");
    REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(LPathLibrary::Combine(Temporary.GetPath(), "Sprites")).IsOk());
    REQUIRE(Registry.GetValue()->Rescan().IsOk());
    REQUIRE(Registry.GetValue()->FindAsset(ShipId) != nullptr);
    CHECK(Registry.GetValue()->FindAsset(ShipId)->File.EndsWith("Moved/Hero.asset"));
}

TEST_CASE("A module's assets are found beside the project's, whose own win by name, and only the project's can change")
{
    const MTemporaryDirectory Project;
    const MTemporaryDirectory Module;
    const auto Add = [](const MTemporaryDirectory& Folder, FStringView Path, FStringView Type)
    {
        const FAssetId Id = FAssetId::New();
        Folder.WriteAsset(Path, Type, Id);
        return Id;
    };
    const FAssetId OwnBox = Add(Project, "Shapes/Box.asset", "Mesh");

    // The project also has a folder named like the module, with the same file in it
    const FAssetId SameFolderBox = Add(Project, "Blocks/Shapes/Crate.asset", "Mesh");
    const FAssetId ModuleBox = Add(Module, "Shapes/Box.asset", "Mesh");
    const FAssetId ModuleCrate = Add(Module, "Shapes/Crate.asset", "Mesh");
    const FAssetId ModuleCone = Add(Module, "Shapes/Cone.asset", "Mesh");
    const FAssetId ModuleBlock = Add(Module, "Prefabs/Block.asset", "Prefab");
    const TArray<FModuleContent> Modules = {{"Blocks", FString(Module.GetPath())}};

    const TResult<TUniquePtr<MAssetRegistry>> Created =
        MAssetRegistry::Create(Project.GetPath(), FAssetsTestTypes::Get(), Modules);
    REQUIRE(Created.IsOk());
    const MAssetRegistry& Registry = *Created.GetValue();
    REQUIRE(Registry.Num() == 6);
    CHECK(Registry.GetContentDirectory() == Project.GetPath());

    // The path people see starts with the module's name; the one in the content folder does not
    CHECK(Registry.FindAsset(ModuleCone)->Module == "Blocks");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(ModuleCone)) == "Blocks/Shapes/Cone");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(ModuleBlock)) == "Blocks/Prefabs/Block");
    CHECK(Registry.GetContentPath(*Registry.FindAsset(ModuleCone)) == "Shapes/Cone.asset");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(SameFolderBox)) == "Content/Blocks/Shapes/Crate");

    const auto Resolves = [&Registry](FStringView Text, FAssetId Wanted)
    {
        const TResult<FAssetEntry> Entry = Registry.Resolve(Text);
        INFO(Text);
        REQUIRE(Entry.IsOk());
        CHECK(Entry->Id == Wanted);
    };
    Resolves("Box", OwnBox);
    Resolves("Shapes/Box", OwnBox);
    Resolves("Content/Shapes/Box", OwnBox);
    Resolves("Blocks/Shapes/Box", ModuleBox);
    Resolves("Blocks/Shapes/Box.asset", ModuleBox);
    Resolves("Cone", ModuleCone);
    Resolves("Block", ModuleBlock);
    Resolves("blocks/prefabs/block", ModuleBlock);
    Resolves("Crate", SameFolderBox);
    Resolves("Blocks/Shapes/Crate", ModuleCrate);
    Resolves("Content/Blocks/Shapes/Crate", SameFolderBox);
    CHECK(Registry.Resolve("Content/Cone").IsError());

    CHECK(MAssetRegistry::CheckCanChange(*Registry.FindAsset(OwnBox)).IsOk());
    const TResult<void> Refused = MAssetRegistry::CheckCanChange(*Registry.FindAsset(ModuleBox));
    REQUIRE(Refused.IsError());
    CHECK(Refused.GetError().Message == "Box belongs to the module Blocks. Duplicate it to change it.");

    // A project without a content folder still has the modules'
    const FString Missing = LPathLibrary::Combine(Project.GetPath(), "Missing");
    CHECK(MAssetRegistry::Create(Missing, FAssetsTestTypes::Get(), Modules).GetValue()->Num() == 4);
    CHECK(MAssetRegistry::Create(Project.GetPath(), FAssetsTestTypes::Get()).GetValue()->Num() == 2);
}
