#include "AssetImport/Library/FAssetImporter.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"

static constexpr FLogCategory LogAssetImporter{"Authoring"};

TResult<int32> FAssetImporter::ImportNewFiles(FStringView ContentDirectory, const MAssetTypes& AssetTypes)
{
    if (!FFileSystem::IsDirectory(ContentDirectory))
    {
        return 0;
    }

    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    ENGINE_RETURN_IF_ERROR(Files);

    int32 Created = 0;
    TArray<FString> Skipped;
    for (const FString& File : Files.GetValue())
    {
        // A scene's objects belong to the scene, which is the asset
        if (FAssetMetaFile::IsMetaPath(File) || FScene::IsObjectFile(File))
        {
            continue;
        }

        const FString Extension = FPath::GetExtension(File).ToLower();
        const FAssetTypeDesc* const Type = AssetTypes.FindByExtension(Extension);
        if (Type == nullptr)
        {
            if (!Skipped.Contains(Extension))
            {
                Skipped.Add(Extension);
                FLog::Info(LogAssetImporter, "Files ending in '.{}' are not assets: no module loads them.", Extension);
            }
            continue;
        }

        const FString MetaPath = FAssetMetaFile::GetMetaPath(File);
        if (FFileSystem::IsFile(MetaPath))
        {
            continue;
        }

        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = FString(Type->Name.GetText());
        ENGINE_RETURN_IF_ERROR(FAssetMetaFile::Save(Meta, MetaPath));

        FLog::Info(LogAssetImporter, "Imported '{}' as {} {}.", File, Meta.Type, Meta.Id);
        ++Created;
    }
    return Created;
}
