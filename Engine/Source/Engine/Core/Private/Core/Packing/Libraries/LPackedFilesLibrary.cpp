#include "Core/Packing/Libraries/LPackedFilesLibrary.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Packing/Objects/MPackedFile.h"

struct LPackedFilesLibrary::FMount final
{
    /** The packed file */
    TSharedPtr<const MPackedFile> Pack;

    /** The folder, whole and with slashes */
    FString Folder;
};

TArray<LPackedFilesLibrary::FMount>& LPackedFilesLibrary::GetMounts()
{
    static TArray<FMount> Mounts;
    return Mounts;
}

void LPackedFilesLibrary::Mount(TSharedPtr<const MPackedFile> Pack, FStringView Folder)
{
    FMount Made;
    Made.Pack = MoveTemp(Pack);
    Made.Folder = LPathLibrary::Normalize(LPathLibrary::MakeAbsolute(Folder));
    GetMounts().Insert(MoveTemp(Made), 0);
}

void LPackedFilesLibrary::UnmountAll()
{
    GetMounts().Clear();
}

bool LPackedFilesLibrary::IsAnyMounted()
{
    return !GetMounts().IsEmpty();
}

bool LPackedFilesLibrary::IsMounted(FStringView Name)
{
    return GetMounts().ContainsByPredicate([Name](const FMount& Mount) { return Mount.Pack->GetName().View().Equals(Name, ECaseSensitivity::Insensitive); });
}

TArray<FString> LPackedFilesLibrary::GetNames()
{
    TArray<FString> Names;
    for (const FMount& Mount : GetMounts())
    {
        Names.Insert(Mount.Pack->GetName(), 0);
    }
    return Names;
}

TOptional<FString> LPackedFilesLibrary::GetInside(const FMount& Mount, FStringView Path)
{
    const FString Whole = LPathLibrary::Normalize(LPathLibrary::MakeAbsolute(Path));
    if (LPathLibrary::IsSame(Whole, Mount.Folder))
    {
        return FString();
    }
    if (Whole.Len() <= Mount.Folder.Len() + 1 || !LPathLibrary::IsInside(Whole, Mount.Folder))
    {
        return {};
    }
    return FString(Whole.View().RightChop(Mount.Folder.Len() + 1));
}

TOptional<LPackedFilesLibrary::FPlace> LPackedFilesLibrary::Find(FStringView Path)
{
    for (const FMount& Mount : GetMounts())
    {
        if (const TOptional<FString> Inside = GetInside(Mount, Path); Inside.IsSet())
        {
            if (const int32 Entry = Mount.Pack->Find(Inside.GetValue()); Entry != IndexNone)
            {
                FPlace Place;
                Place.Pack = Mount.Pack.Get();
                Place.Entry = Entry;
                return Place;
            }
        }
    }
    return {};
}

int32 LPackedFilesLibrary::FindFirst(const FMount& Mount, FStringView Start)
{
    const TArray<FPackEntry>& Entries = Mount.Pack->GetEntries();
    int32 Low = 0;
    int32 High = Entries.Num();
    while (Low < High)
    {
        const int32 Middle = (Low + High) / 2;
        if (MPackedFile::IsBefore(Entries[Middle].Path, Start))
        {
            Low = Middle + 1;
        }
        else
        {
            High = Middle;
        }
    }
    return Low;
}

void LPackedFilesLibrary::ForEach(const FMount& Mount, FStringView Inside, const TFunction<void(FStringView)>& Work)
{
    // The files are in order, so those of a folder lie in a row after its name and a slash
    const FString Start = Inside.IsEmpty() ? FString() : FString::Format("{}/", Inside);
    const TArray<FPackEntry>& Entries = Mount.Pack->GetEntries();
    for (int32 Index = FindFirst(Mount, Start); Index < Entries.Num() && Entries[Index].Path.View().StartsWith(Start, ECaseSensitivity::Insensitive); ++Index)
    {
        Work(Entries[Index].Path.View().RightChop(Start.Len()));
    }
}

bool LPackedFilesLibrary::HasFolder(FStringView Path)
{
    return GetMounts().ContainsByPredicate([Path](const FMount& Mount)
    {
        const TOptional<FString> Inside = GetInside(Mount, Path);
        if (!Inside.IsSet())
        {
            return false;
        }
        const FString Start = Inside->IsEmpty() ? FString() : FString::Format("{}/", Inside.GetValue());
        const int32 First = FindFirst(Mount, Start);
        return First < Mount.Pack->GetEntries().Num() && Mount.Pack->GetEntries()[First].Path.View().StartsWith(Start, ECaseSensitivity::Insensitive);
    });
}

bool LPackedFilesLibrary::AddFiles(FStringView Directory, bool bRecursive, TArray<FString>& OutFiles)
{
    bool bAny = false;
    for (const FMount& Mount : GetMounts())
    {
        if (const TOptional<FString> Inside = GetInside(Mount, Directory); Inside.IsSet())
        {
            ForEach(Mount, Inside.GetValue(), [&](FStringView Rest)
            {
                bAny = true;
                if (bRecursive || Rest.Find("/") == IndexNone)
                {
                    OutFiles.Add(LPathLibrary::Combine(Directory, Rest));
                }
            });
        }
    }
    return bAny;
}

bool LPackedFilesLibrary::AddFolders(FStringView Directory, TArray<FString>& OutFolders)
{
    bool bAny = false;
    for (const FMount& Mount : GetMounts())
    {
        if (const TOptional<FString> Inside = GetInside(Mount, Directory); Inside.IsSet())
        {
            ForEach(Mount, Inside.GetValue(), [&](FStringView Rest)
            {
                bAny = true;
                if (const int32 Slash = Rest.Find("/"); Slash != IndexNone)
                {
                    OutFolders.AddUnique(LPathLibrary::Combine(Directory, Rest.Left(Slash)));
                }
            });
        }
    }
    return bAny;
}
