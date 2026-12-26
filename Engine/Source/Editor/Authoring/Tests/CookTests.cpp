#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"
#include "Authoring/AssetImport/Libraries/LCookLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "MAuthoringTestProject.h"

TEST_CASE("A model is cooked in clusters, once until it changes")
{
    static constexpr uint8 Pebble[] = {
#embed "../../../Engine/Assets/Tests/Data/Pebble.glb"
    };
    const FStringView Model(reinterpret_cast<const char*>(Pebble), sizeof(Pebble));
    const FString Folder =
        LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonCookTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Folder).IsOk());
    MJobSystem Jobs(2);
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = FString(FAssetsAssetTypes::Mesh.GetText());
    const FString File = LPathLibrary::Combine(Folder, "Pebble.asset");
    REQUIRE(LAssetFileLibrary::Save(File, Meta, Model).IsOk());
    const TResult<LCookLibrary::FReport> Report = LCookLibrary::CookModel(File, Folder, Jobs);
    REQUIRE(Report.IsOk());
    CHECK(Report->Clusters > 0);
    const uint64 Key = LCookedFileLibrary::ReadKey(File).GetValue();
    const TResult<TArray<uint8>> Cooked = LFileSystemLibrary::ReadBinaryFile(LCookedFileLibrary::GetPath(Folder, Key, "mesh"));
    REQUIRE(Cooked.IsOk());
    const TResult<FMeshData> Data = LCookedFileLibrary::ReadMesh(Cooked.GetValue(), Key);
    REQUIRE(Data.IsOk());
    CHECK(Data->Clusters.Num() == Report->Clusters);
    CHECK(Data->Indices.Num() == LGltfFileLibrary::Load(File)->Indices.Num());
    CHECK(LCookLibrary::CookModel(File, Folder, Jobs)->bUpToDate);
    CHECK(LFileSystemLibrary::DeleteDirectoryRecursively(Folder).IsOk());
}
