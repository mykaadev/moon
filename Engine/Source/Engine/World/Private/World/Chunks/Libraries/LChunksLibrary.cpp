#include "World/Chunks/Libraries/LChunksLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Packing/Libraries/LPackedFilesLibrary.h"
#include "Core/Packing/Libraries/LProgramKeyLibrary.h"
#include "Core/Packing/Objects/MPackedFile.h"

static constexpr FLogCategory LogChunks = FLogCategory("Chunks");

bool LChunksLibrary::Has(FStringView Name)
{
    return !LPackedFilesLibrary::IsAnyMounted() || LPackedFilesLibrary::IsMounted(Name);
}

TResult<void> LChunksLibrary::MountAll(FStringView ProjectDirectory)
{
    const FString Folder = LPathLibrary::Combine(ProjectDirectory, PacksFolder);
    if (!LFileSystemLibrary::IsDirectory(Folder))
    {
        return {};
    }
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Folder);
    ENGINE_RETURN_IF_ERROR(Files);
    const TOptional<FPackKey> Key = LProgramKeyLibrary::Find();
    TArray<TSharedPtr<const MPackedFile>> Packs;
    bool bBase = false;
    for (const FString& File : *Files)
    {
        if (!LPathLibrary::GetExtension(File).Equals(PackExtension, ECaseSensitivity::Insensitive))
        {
            continue;
        }
        const bool bIsBase = LPathLibrary::GetBaseFileName(File).Equals(BaseName, ECaseSensitivity::Insensitive);
        TResult<TUniquePtr<MPackedFile>> Opened = MPackedFile::Open(File, Key.IsSet() ? &Key.GetValue() : nullptr);
        if (Opened.IsError())
        {
            if (bIsBase)
            {
                return Opened.GetError();
            }
            LLogLibrary::Error(LogChunks, "A part of the game is left out: {}", Opened.GetError().Message);
            continue;
        }
        bBase = bBase || bIsBase;
        Packs.Insert(TSharedPtr<const MPackedFile>(Opened.StealValue()), bIsBase ? 0 : Packs.Num());
    }
    if (!Packs.IsEmpty() && !bBase)
    {
        return MakeError("The game has no '{}.{}' in '{}'. Copy the whole game again.", BaseName, PackExtension, Folder);
    }
    for (TSharedPtr<const MPackedFile>& Pack : Packs)
    {
        LLogLibrary::Info(LogChunks, "The game has '{}' with {} files.", Pack->GetName(), Pack->GetEntries().Num());
        LPackedFilesLibrary::Mount(MoveTemp(Pack), ProjectDirectory);
    }
    return {};
}
