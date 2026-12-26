#include "AssetRegistryTestTypes.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"

TEST_CASE("An asset file is found by its id without a registry")
{
    const MTemporaryDirectory Temporary;
    const FAssetId Id = FAssetId::New();
    Temporary.WriteAsset("Icons/Game.asset", "Texture", Id, "image");
    CHECK(LAssetFileLibrary::FindFile(Temporary.GetPath(), Id).EndsWith("Icons/Game.asset"));
    CHECK(LAssetFileLibrary::FindFile(Temporary.GetPath(), FAssetId::New()).IsEmpty());
}

TEST_CASE("An asset file holds its head, then its data byte for byte")
{
    const MTemporaryDirectory Temporary;
    const FString Path = LPathLibrary::Combine(Temporary.GetPath(), "Ship.asset");
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = "Texture";
    const FString Bytes("\x89PNG\r\n\x1a\n\0\0#~ data\nend", 20);
    REQUIRE(LAssetFileLibrary::Save(Path, Meta, Bytes).IsOk());
    const TResult<TArray<uint8>> Data = LAssetFileLibrary::LoadData(Path);
    REQUIRE(Data.IsOk());
    CHECK(FString(reinterpret_cast<const char*>(Data->GetData()), Data->Num()) == Bytes);
    CHECK(LAssetFileLibrary::LoadMetaOf(Path).Id == Meta.Id);

    // The head and the data each change alone
    Meta.TextureImport.bSharpPixels = true;
    REQUIRE(LAssetFileLibrary::SaveMeta(Path, Meta).IsOk());
    CHECK(*LAssetFileLibrary::LoadText(Path) == Bytes);
    REQUIRE(LAssetFileLibrary::SaveData(Path, "new").IsOk());
    CHECK(*LAssetFileLibrary::LoadText(Path) == "new");
    CHECK(LAssetFileLibrary::LoadMetaOf(Path).TextureImport.bSharpPixels);
}

TEST_CASE("An asset file's data starts on the line after its mark")
{
    CHECK(LAssetFileLibrary::GetDataLine("[Asset]\nId = \"1\"\n#~ data\n[Widget]\n") == 4);
    CHECK(LAssetFileLibrary::GetDataLine("[Asset]\r\n#~ data\r\nA") == 3);
    CHECK(LAssetFileLibrary::GetDataLine("[Widget]\n") == 1);
}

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

TEST_CASE("The asset registry names every asset of many that change together, and scans again only for a new head")
{
    const MTemporaryDirectory Temporary;
    TArray<FAssetId> Ids;
    for (int32 Index = 0; Index < 30; ++Index)
    {
        Ids.Add(FAssetId::New());
        Temporary.WriteAsset(FString::Format("Image{}.asset", Index), "Texture", Ids.Last(), "first");
    }
    MJobSystem Jobs(3);
    TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get(), {}, &Jobs);
    REQUIRE(Created.IsOk());
    MAssetRegistry& Registry = *Created.GetValue();
    Registry.WatchFiles();
    const auto ReportsAll = [&Registry](const TArray<FAssetId>& Wanted)
    {
        TArray<FAssetId> Seen;
        for (int32 Attempt = 0; Attempt < 100 && Seen.Num() < Wanted.Num(); ++Attempt)
        {
            Registry.PollChanges();
            for (const FAssetId Id : Registry.GetChangedAssets())
            {
                Seen.AddUnique(Id);
            }
            LSystemLibrary::Sleep(0.05);
        }
        return !Wanted.ContainsByPredicate([&Seen](FAssetId Id)
        {
            return !Seen.Contains(Id);
        });
    };

    const uint64 Scans = Registry.GetScanCount();
    for (int32 Index = 0; Index < Ids.Num(); ++Index)
    {
        Temporary.WriteAsset(FString::Format("Image{}.asset", Index), "Texture", Ids[Index], "second image");
    }
    CHECK(ReportsAll(Ids));
    CHECK(Registry.GetScanCount() == Scans);

    // One of two changed files has the head of another asset now
    const FAssetId Other = FAssetId::New();
    Temporary.WriteAsset("Image0.asset", "Texture", Ids[0], "third image");
    Temporary.WriteAsset("Image1.asset", "Texture", Other, "third image");
    CHECK(ReportsAll({Ids[0], Ids[1], Other}));
    CHECK(Registry.FindAsset(Ids[1]) == nullptr);
    CHECK(Registry.FindAsset(Other) != nullptr);
}
#endif

TEST_CASE("An asset keeps its id and type through a save and load")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = LPathLibrary::Combine(Temporary.GetPath(), "Ship.asset");

    FAssetMeta Original;
    Original.Id = FAssetId::New();
    Original.Type = "Texture";
    REQUIRE(LAssetFileLibrary::Save(MetaPath, Original, "image").IsOk());

    const TResult<FAssetMeta> Loaded = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Id == Original.Id);
    CHECK(Loaded->Type == "Texture");
}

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

TEST_CASE("A mesh's import settings go under [Import] only when they differ from the defaults, and read back")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = LPathLibrary::Combine(Temporary.GetPath(), "Rock.asset");

    FAssetMeta Rock;
    Rock.Id = FAssetId::New();
    Rock.Type = "Mesh";
    REQUIRE(LAssetFileLibrary::Save(MetaPath, Rock, "glb").IsOk());
    const TResult<FString> Plain = LFileSystemLibrary::ReadTextFile(MetaPath);
    REQUIRE(Plain.IsOk());
    CHECK_FALSE(Plain->Contains("[Import]"));
    const TResult<FAssetMeta> On = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(On.IsOk());
    CHECK(On->MeshImport.Scale == 1.0f);

    Rock.MeshImport.Scale = 2.5f;
    REQUIRE(LAssetFileLibrary::SaveMeta(MetaPath, Rock).IsOk());
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(MetaPath);
    REQUIRE(Text.IsOk());
    CHECK(Text->Contains("[Import]\nScale = 2.5"));
    const TResult<FAssetMeta> Off = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Off.IsOk());
    CHECK(Off->MeshImport.Scale == 2.5f);

    // A picture has its own, and takes none of a mesh's
    FAssetMeta Picture;
    Picture.Id = FAssetId::New();
    Picture.Type = "Texture";
    Picture.MeshImport.Scale = 2.5f;
    Picture.TextureImport.bSharpPixels = true;
    REQUIRE(LAssetFileLibrary::SaveMeta(MetaPath, Picture).IsOk());
    const TResult<FAssetMeta> Read = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Read.IsOk());
    CHECK(Read->MeshImport.Scale == 1.0f);
    CHECK(Read->TextureImport.bSharpPixels);
}

TEST_CASE("A mesh whose [Import] cannot be read keeps its id, with the default settings and a warning")
{
    const MTemporaryDirectory Temporary;
    const FString MetaPath = LPathLibrary::Combine(Temporary.GetPath(), "Rock.asset");
    const FAssetId Id = FAssetId::New();
    const FString Header = FString::Format("[Asset]\nId = \"{}\"\nType = \"Mesh\"\n\n[Import]\n", Id);

    REQUIRE(LFileSystemLibrary::WriteTextFile(MetaPath, Header + "Scale = \"yes\"\n#~ data\n").IsOk());
    TArray<FString> Warnings;
    const TResult<FAssetMeta> Bad = LAssetFileLibrary::LoadMeta(MetaPath, &Warnings);
    REQUIRE(Bad.IsOk());
    CHECK(Bad->Id == Id);
    CHECK(Bad->MeshImport.Scale == 1.0f);
    CHECK(Warnings.Num() == 1);

    // A key it does not know is named, and the rest still reads
    REQUIRE(LFileSystemLibrary::WriteTextFile(MetaPath, Header + "Scale = 2.5\nScael = 3.0\n#~ data\n").IsOk());
    Warnings.Clear();
    const TResult<FAssetMeta> Typo = LAssetFileLibrary::LoadMeta(MetaPath, &Warnings);
    REQUIRE(Typo.IsOk());
    CHECK(Typo->MeshImport.Scale == 2.5f);
    REQUIRE(Warnings.Num() == 1);
    CHECK(Warnings[0].Contains("Scael"));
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

TEST_CASE("The registry reports duplicate ids")
{
    const MTemporaryDirectory Temporary;
    const FAssetId SharedId = FAssetId::New();
    Temporary.WriteAsset("A.asset", "Texture", SharedId, "a");
    Temporary.WriteAsset("B.asset", "Texture", SharedId, "b");

    const TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsError());
    CHECK(Registry.GetError().Message.Contains("same asset id"));
}

TEST_CASE("A missing content directory gives an empty registry")
{
    const MTemporaryDirectory Temporary;
    const TResult<TUniquePtr<MAssetRegistry>> Registry =
        MAssetRegistry::Create(LPathLibrary::Combine(Temporary.GetPath(), "Missing"), FAssetsTestTypes::Get());
    REQUIRE(Registry.IsOk());
    CHECK(Registry.GetValue()->Num() == 0);
}

TEST_CASE("A reflected asset id saves as its GUID text and reads back")
{
    const FStructInfo& User = LReflectionLibrary::GetStruct<FSavedAssetUser>();
    REQUIRE(User.Properties[0].Type == EPropertyType::AssetId);

    FSavedAssetUser Value;
    CHECK(LPropertyTextLibrary::Write(User, &Value).IsEmpty());
    Value.Texture = FAssetId::New();
    const FString Text = LPropertyTextLibrary::Write(User, &Value);
    CHECK(Text == FString::Format("Texture = \"{}\"\n", Value.Texture.ToString()));

    FSavedAssetUser Read;
    REQUIRE(LPropertyTextLibrary::Read(User, &Read, Text).IsOk());
    CHECK(Read.Texture == Value.Texture);
    CHECK(LPropertyTextLibrary::Read(User, &Read, "Texture = \"not a guid\"").IsError());
}

TEST_CASE("An asset shows by its name and is found by its name, its path with or without extension, or its id")
{
    const MTemporaryDirectory Temporary;
    const auto Add = [&Temporary](FStringView Path, FStringView Type)
    {
        const FAssetId Id = FAssetId::New();
        Temporary.WriteAsset(Path, Type, Id);
        return Id;
    };
    const FAssetId Ship = Add("Sprites/Ship.asset", "Texture");
    const FAssetId CrateMesh = Add("Meshes/Crate.asset", "Mesh");
    const FAssetId CratePrefab = Add("Prefabs/Crate.asset", "Prefab");
    const FAssetId Arena = Add("Scenes/Arena.asset", "Scene");
    const FAssetId Chase = Add("Prefabs/Camera/ChaseCamera.asset", "Prefab");
    const TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Temporary.GetPath(), FAssetsTestTypes::Get());
    REQUIRE(Created.IsOk());
    const MAssetRegistry& Registry = *Created.GetValue();

    // Names never show the extension; the path in Content keeps it
    CHECK(MAssetRegistry::GetDisplayName(*Registry.FindAsset(Ship)) == "Ship");
    CHECK(MAssetRegistry::GetDisplayName(*Registry.FindAsset(Arena)) == "Arena");
    CHECK(Registry.GetContentPath(*Registry.FindAsset(CratePrefab)) == "Prefabs/Crate.asset");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(Ship)) == "Content/Sprites/Ship");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(CratePrefab)) == "Content/Prefabs/Crate");
    CHECK(Registry.GetDisplayPath(*Registry.FindAsset(Chase)) == "Content/Prefabs/Camera/ChaseCamera");
    CHECK(Registry.Describe(*Registry.FindAsset(CratePrefab)) == "Crate \xC2\xB7 Prefab \xC2\xB7 Content/Prefabs/Crate");

    const auto Resolves = [&Registry](FStringView Text, FAssetId Wanted, TOptional<FName> Type = {})
    {
        const TResult<FAssetEntry> Entry = Type.IsSet() ? Registry.Resolve(Text, *Type) : Registry.Resolve(Text);
        INFO(Text);
        REQUIRE(Entry.IsOk());
        CHECK(Entry->Id == Wanted);
    };
    Resolves("Sprites/Ship.asset", Ship);
    Resolves("Content/Sprites/Ship", Ship);
    Resolves("ship", Ship);
    Resolves("Ship.asset", Ship);
    Resolves(Ship.ToString(), Ship);
    Resolves("Meshes/Crate", CrateMesh);
    Resolves("Prefabs/Crate", CratePrefab);
    Resolves("Crate", CratePrefab, FAssetsTestTypes::Prefab);
    Resolves("Crate", CrateMesh, FAssetsAssetTypes::Mesh);
    Resolves("Arena", Arena);
    Resolves("ChaseCamera", Chase);
    Resolves("Chase Camera", Chase);
    Resolves("Content/Prefabs/Camera/ChaseCamera", Chase);

    // An ambiguous name lists its matches; a wrong type or a missing asset says so
    const TResult<FAssetEntry> Ambiguous = Registry.Resolve("Crate");
    REQUIRE(Ambiguous.IsError());
    CHECK(Ambiguous.GetError().Message.Contains("Content/Meshes/Crate (mesh)"));
    CHECK(Ambiguous.GetError().Message.Contains("Content/Prefabs/Crate (prefab)"));
    static constexpr FName Placeable[] = {FAssetsTestTypes::Prefab, FAssetsTestTypes::Scene};
    CHECK(Registry.Resolve("Crate", Placeable)->Id == CratePrefab);
    CHECK(Registry.Resolve("Ship", Placeable).GetError().Message.Contains("No prefab or scene is named 'Ship'"));
    CHECK(Registry.Resolve(Ship.ToString(), FAssetsTestTypes::Scene).IsError());
    CHECK(Registry.Resolve("Rover").IsError());
    CHECK(Registry.Resolve("Ship", FAssetsTestTypes::Scene).GetError().Message.Contains("No scene is named 'Ship'"));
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

TEST_CASE("The same id in a project and a module is a problem that names both files")
{
    const MTemporaryDirectory Project;
    const MTemporaryDirectory Module;
    const FAssetId Shared = FAssetId::New();
    Project.WriteAsset("Own.asset", "Mesh", Shared);
    Module.WriteAsset("Theirs.asset", "Mesh", Shared);

    const TResult<TUniquePtr<MAssetRegistry>> Registry =
        MAssetRegistry::Create(Project.GetPath(), FAssetsTestTypes::Get(), {FModuleContent("Blocks", FString(Module.GetPath()))});
    REQUIRE(Registry.IsError());
    CHECK(Registry.GetError().Message.Contains("same asset id"));
    CHECK(Registry.GetError().Message.Contains("Own.asset"));
    CHECK(Registry.GetError().Message.Contains("Theirs.asset"));
}
