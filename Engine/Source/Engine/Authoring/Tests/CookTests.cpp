#include "AssetImport/Library/FCook.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/Library/FCookedFile.h"
#include "Jobs/MJobSystem.h"
#include "MAuthoringTestProject.h"
#include "Meshes/Library/FGltfFile.h"

TEST_CASE("A model is cooked in clusters, once until it changes")
{
    static constexpr uint8 Pebble[] = {
#embed "../../Assets/Tests/Data/Pebble.glb"
    };
    const FStringView Model(reinterpret_cast<const char*>(Pebble), sizeof(Pebble));
    const FString Folder =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonCookTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Folder).IsOk());
    MJobSystem Jobs(2);
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = FString(FAssetsAssetTypes::Mesh.GetText());
    const FString File = FPath::Combine(Folder, "Pebble.asset");
    REQUIRE(FAssetFile::Save(File, Meta, Model).IsOk());
    const TResult<FCook::FReport> Report = FCook::CookModel(File, Folder, Jobs);
    REQUIRE(Report.IsOk());
    CHECK(Report->Clusters > 0);
    const uint64 Key = FCookedFile::ReadKey(File).GetValue();
    const TResult<TArray<uint8>> Cooked = FFileSystem::ReadBinaryFile(FCookedFile::GetPath(Folder, Key, "mesh"));
    REQUIRE(Cooked.IsOk());
    const TResult<FMeshData> Data = FCookedFile::ReadMesh(Cooked.GetValue(), Key);
    REQUIRE(Data.IsOk());
    CHECK(Data->Clusters.Num() == Report->Clusters);
    CHECK(Data->Indices.Num() == FGltfFile::Load(File)->Indices.Num());
    CHECK(FCook::CookModel(File, Folder, Jobs)->bUpToDate);
    CHECK(FFileSystem::DeleteDirectoryRecursively(Folder).IsOk());
}
