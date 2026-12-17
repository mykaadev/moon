#include "AssetImport/Library/FAssetImporter.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FAssetChangeFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/Library/FScene.h"

static constexpr FLogCategory LogAssetImporter = FLogCategory("Authoring");

TResult<int32> FAssetImporter::ImportNewFiles(FStringView ContentDirectory, const MAssetTypes& AssetTypes)
{
    if (!FFileSystem::IsDirectory(ContentDirectory))
    {
        return 0;
    }

    // A file whose .meta a crash left behind gets that one back, and not a new id that nothing points at
    const TResult<bool> TakenBack = FAssetChangeFile::TakeBack(ContentDirectory);
    ENGINE_RETURN_IF_ERROR(TakenBack);
    if (*TakenBack)
    {
        FLog::Warning(LogAssetImporter, "The last change of asset files was cut off, so it was taken back.");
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

        if (FFileSystem::IsFile(FAssetMetaFile::GetMetaPath(File)))
        {
            continue;
        }

        const TResult<FAssetMeta> Meta = FAssetMetaFile::Create(File, Type->Name.GetText());
        ENGINE_RETURN_IF_ERROR(Meta);

        FLog::Info(LogAssetImporter, "Imported '{}' as {} {}.", File, Meta->Type, Meta->Id);
        ++Created;
    }
    return Created;
}
