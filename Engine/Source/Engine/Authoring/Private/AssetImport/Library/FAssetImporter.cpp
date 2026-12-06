#include "AssetImport/Library/FAssetImporter.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"

static constexpr FLogCategory LogAssetImporter{"Authoring"};

TResult<int32> FAssetImporter::ImportNewFiles(FStringView ContentDirectory)
{
    if (!FFileSystem::IsDirectory(ContentDirectory))
    {
        return 0;
    }

    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    if (Files.IsError())
    {
        return Files.GetError();
    }

    int32 Created = 0;
    for (const FString& File : Files.GetValue())
    {
        // A scene's objects belong to the scene, which is the asset
        if (FAssetMetaFile::IsMetaPath(File) || FScene::IsObjectFile(File))
        {
            continue;
        }

        const TOptional<EAssetType> Type = FAssetTypes::FromFileExtension(FPath::GetExtension(File));
        if (!Type.IsSet())
        {
            continue;
        }

        const FString MetaPath = FAssetMetaFile::GetMetaPath(File);
        if (FFileSystem::IsFile(MetaPath))
        {
            continue;
        }

        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = Type.GetValue();
        if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, MetaPath); Saved.IsError())
        {
            return Saved.GetError();
        }

        FLog::Info(LogAssetImporter, "Imported '{}' as {} {}.", File, FAssetTypes::GetName(Meta.Type), Meta.Id);
        ++Created;
    }
    return Created;
}
