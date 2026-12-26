#include "Authoring/AssetImport/Libraries/LAssetImporterLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"
#include "Authoring/Commands/Libraries/LAssetFilesLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Strings/Libraries/LCharLibrary.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

static constexpr FLogCategory LogAssetImporter = FLogCategory("Authoring");

TResult<int32> LAssetImporterLibrary::ImportNewFiles(FStringView ContentDirectory, const MAssetTypeRegistry& AssetTypes)
{
    if (!LFileSystemLibrary::IsDirectory(ContentDirectory))
    {
        return 0;
    }

    // A change of asset files that a crash cut off is taken back
    const TResult<bool> TakenBack = LAssetChangeFileLibrary::TakeBack(ContentDirectory);
    ENGINE_RETURN_IF_ERROR(TakenBack);
    if (*TakenBack)
    {
        LLogLibrary::Warning(LogAssetImporter, "The last change of asset files was cut off, so it was taken back.");
    }

    // A new file of a known type becomes an asset file
    TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(ContentDirectory, true);
    ENGINE_RETURN_IF_ERROR(Files);
    Files->RemoveAll([](const FString& File)
    {
        return LAssetFileLibrary::IsAssetPath(File) || LSceneLibrary::IsEntityFile(File);
    });
    const TResult<TArray<FString>> SplitModels = FindSplitModels(*Files);
    if (SplitModels.IsError())
    {
        // Any new file may be one that this model names, and must stay beside it then
        LLogLibrary::Warning(LogAssetImporter, "{} New files become assets once it can be read.", SplitModels.GetError().Message);
        return 0;
    }
    int32 Created = 0;
    TArray<FString> Skipped;
    for (const FString& File : Files.GetValue())
    {
        const FString Extension = LPathLibrary::GetExtension(File).ToLower();
        if (SplitModels->Contains(File.ToLower()))
        {
            continue;
        }
        const FAssetTypeDesc* const Type = AssetTypes.FindByExtension(Extension);
        if (Type == nullptr)
        {
            if (!Skipped.Contains(Extension))
            {
                Skipped.Add(Extension);
                LLogLibrary::Info(LogAssetImporter, "Files ending in '.{}' are not assets: no module loads them.", Extension);
            }
            continue;
        }

        // The file's bytes go into an asset file beside it, which takes its place
        const TResult<FString> Bytes = LFileSystemLibrary::ReadTextFile(File);
        if (Bytes.IsError())
        {
            LLogLibrary::Warning(LogAssetImporter, "{} It is not an asset yet.", Bytes.GetError().Message);
            continue;
        }
        FString Target = LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(File), LPathLibrary::GetBaseFileName(File));
        for (int32 Number = 2; LFileSystemLibrary::Exists(Target); ++Number)
        {
            Target = LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(File), FString::Format("{}_{}", LPathLibrary::GetBaseFileName(File), Number));
        }
        const TResult<FAssetMeta> Meta = LAssetFileLibrary::Create(Target, Type->Name.GetText(), *Bytes);
        ENGINE_RETURN_IF_ERROR(Meta);
        if (const TResult<void> Deleted = LFileSystemLibrary::DeleteFile(File); Deleted.IsError())
        {
            // Another program has it open. The asset goes again, or each later import would make one more
            ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::DeleteFile(Target));
            LLogLibrary::Warning(LogAssetImporter, "{} It is not an asset yet.", Deleted.GetError().Message);
            continue;
        }
        LLogLibrary::Info(LogAssetImporter, "Imported '{}' as {} {}.", File, Meta->Type, Meta->Id);
        ++Created;
    }
    return Created;
}

TResult<TArray<FString>> LAssetImporterLibrary::FindSplitModels(TArrayView<const FString> Files)
{
    // Its images would become assets, and the model could not find them any more
    TArray<FString> Found;
    for (const FString& File : Files)
    {
        const TResult<void> Importable = LAssetFilesLibrary::CheckImportable(File);
        if (Importable.IsOk())
        {
            continue;
        }
        const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(File);
        ENGINE_RETURN_IF_ERROR(Text);
        LLogLibrary::Warning(LogAssetImporter, "{} It stays where it is, with the files it names.", Importable.GetError().Message);
        Found.Add(File.ToLower());
        Found.Append(FindNamedFiles(File, *Text));
    }
    return Found;
}

TArray<FString> LAssetImporterLibrary::FindNamedFiles(FStringView File, FStringView Text)
{
    // Images and buffers name their files as "uri": "Rock.png", from the folder of the model
    static constexpr FStringView Key = "\"uri\"";
    const FString Folder = LPathLibrary::GetDirectory(File);
    TArray<FString> Named;
    for (int32 At = Text.Find(Key); At != IndexNone; At = Text.Find(Key, ECaseSensitivity::Sensitive, At + 1))
    {
        const int32 Begin = Text.Find("\"", ECaseSensitivity::Sensitive, At + Key.Len());
        const int32 End = Begin != IndexNone ? Text.Find("\"", ECaseSensitivity::Sensitive, Begin + 1) : IndexNone;
        if (End == IndexNone)
        {
            break;
        }
        const FStringView Uri = Text.Mid(Begin + 1, End - Begin - 1);
        if (!Uri.StartsWith("data:"))
        {
            Named.Add(FindUri(Folder, Uri).ToLower());
        }
    }
    return Named;
}

FString LAssetImporterLibrary::FindUri(FStringView Folder, FStringView Uri)
{
    // Only as text: a uri may hold bytes that no path can have, and LPathLibrary stops the program on them
    TArray<FString> Parts = FString(Folder).Split("/");
    for (const FString& Part : DecodeUri(Uri).Replace("\\", "/").Split("/", true))
    {
        if (Part == ".." && !Parts.IsEmpty())
        {
            (void)Parts.Pop();
        }
        else if (Part != ".")
        {
            Parts.Add(Part);
        }
    }
    return FString::Join(Parts, "/");
}

FString LAssetImporterLibrary::DecodeUri(FStringView Uri)
{
    // Two hex digits behind a percent sign are one byte
    FString Decoded;
    for (int32 Index = 0; Index < Uri.Len(); ++Index)
    {
        const bool bEscaped = Uri[Index] == '%' && Index + 2 < Uri.Len();
        const int32 High = bEscaped ? LCharLibrary::GetHexValue(Uri[Index + 1]) : -1;
        const int32 Low = bEscaped ? LCharLibrary::GetHexValue(Uri[Index + 2]) : -1;
        if (High < 0 || Low < 0)
        {
            Decoded.AppendChar(Uri[Index]);
            continue;
        }
        Decoded.AppendChar(static_cast<char>((High << 4) | Low));
        Index += 2;
    }
    return Decoded;
}
