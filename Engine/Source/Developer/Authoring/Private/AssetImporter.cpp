#include "AssetImporter.h"

#include "AssetMeta.h"
#include "AssetType.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "World/Level.h"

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
        // A level's objects belong to the level, which is the asset
        if (FAssetMeta::IsMetaPath(File) || FLevel::IsObjectFile(File))
        {
            continue;
        }

        const TOptional<EAssetType> Type = FAssetTypes::FromFileExtension(FPath::GetExtension(File));
        if (!Type.IsSet())
        {
            continue;
        }

        const FString MetaPath = FAssetMeta::GetMetaPath(File);
        if (FFileSystem::IsFile(MetaPath))
        {
            continue;
        }

        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = Type.GetValue();
        if (const TResult<void> Saved = Meta.Save(MetaPath); Saved.IsError())
        {
            return Saved.GetError();
        }

        FLog::Info(LogAssetImporter, "Imported '{}' as {} {}.", File, FAssetTypes::GetName(Meta.Type), Meta.Id);
        ++Created;
    }
    return Created;
}
