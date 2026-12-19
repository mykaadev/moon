#include "AssetImport/Library/FAssetImporter.h"

#include "Assets/Library/FAssetFile.h"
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

    // A change of asset files that a crash cut off is taken back
    const TResult<bool> TakenBack = FAssetChangeFile::TakeBack(ContentDirectory);
    ENGINE_RETURN_IF_ERROR(TakenBack);
    if (*TakenBack)
    {
        FLog::Warning(LogAssetImporter, "The last change of asset files was cut off, so it was taken back.");
    }

    // A new file of a known type becomes an asset file
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    ENGINE_RETURN_IF_ERROR(Files);
    int32 Created = 0;
    TArray<FString> Skipped;
    for (const FString& File : Files.GetValue())
    {
        const FString Extension = FPath::GetExtension(File).ToLower();
        if (FAssetFile::IsAssetPath(File) || FScene::IsEntityFile(File))
        {
            continue;
        }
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

        // The file's bytes go into an asset file beside it, which takes its place
        const TResult<FString> Bytes = FFileSystem::ReadTextFile(File);
        ENGINE_RETURN_IF_ERROR(Bytes);
        FString Target = FAssetFile::GetPath(FPath::GetDirectory(File), FPath::GetBaseFileName(File));
        for (int32 Number = 2; FFileSystem::Exists(Target); ++Number)
        {
            Target = FAssetFile::GetPath(FPath::GetDirectory(File), FString::Format("{}_{}", FPath::GetBaseFileName(File), Number));
        }
        const TResult<FAssetMeta> Meta = FAssetFile::Create(Target, Type->Name.GetText(), *Bytes);
        ENGINE_RETURN_IF_ERROR(Meta);
        ENGINE_RETURN_IF_ERROR(FFileSystem::DeleteFile(File));
        FLog::Info(LogAssetImporter, "Imported '{}' as {} {}.", File, Meta->Type, Meta->Id);
        ++Created;
    }
    return Created;
}
