#include "Core/Packing/Objects/MMappedFile.h"

#if defined(_WIN32)
    #include "Core/Strings/Libraries/LWideTextLibrary.h"

    #include <windows.h>
#else
    #include <fcntl.h>
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <unistd.h>
#endif

TResult<TUniquePtr<MMappedFile>> MMappedFile::Open(FStringView Path)
{
    TUniquePtr<MMappedFile> Made(new MMappedFile());
#if defined(_WIN32)
    const HANDLE File = CreateFileW(LWideTextLibrary::FromUtf8(Path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (File == INVALID_HANDLE_VALUE)
    {
        return MakeError("Cannot open '{}' for reading. Make sure that the file exists.", Path);
    }
    Made->File = File;
    LARGE_INTEGER Size;
    if (!GetFileSizeEx(File, &Size) || Size.QuadPart <= 0)
    {
        return MakeError("'{}' is empty.", Path);
    }
    Made->Size = static_cast<uint64>(Size.QuadPart);
    Made->Mapping = CreateFileMappingW(File, nullptr, PAGE_READONLY, 0, 0, nullptr);
    Made->Start = Made->Mapping != nullptr ? static_cast<const uint8*>(MapViewOfFile(Made->Mapping, FILE_MAP_READ, 0, 0, 0)) : nullptr;
#else
    const int File = open(FString(Path).GetCStr(), O_RDONLY);
    struct stat Facts = {};
    if (File < 0 || fstat(File, &Facts) != 0 || Facts.st_size <= 0)
    {
        if (File >= 0)
        {
            close(File);
        }
        return MakeError("Cannot open '{}' for reading. Make sure that the file exists.", Path);
    }
    Made->Size = static_cast<uint64>(Facts.st_size);
    void* const Start = mmap(nullptr, static_cast<size_t>(Facts.st_size), PROT_READ, MAP_PRIVATE, File, 0);
    close(File);
    Made->Start = Start != MAP_FAILED ? static_cast<const uint8*>(Start) : nullptr;
#endif
    if (Made->Start == nullptr)
    {
        return MakeError("Cannot read '{}'.", Path);
    }
    return Made;
}

MMappedFile::~MMappedFile()
{
#if defined(_WIN32)
    if (Start != nullptr)
    {
        UnmapViewOfFile(Start);
    }
    if (Mapping != nullptr)
    {
        CloseHandle(Mapping);
    }
    if (File != nullptr)
    {
        CloseHandle(File);
    }
#else
    if (Start != nullptr)
    {
        munmap(const_cast<uint8*>(Start), static_cast<size_t>(Size));
    }
#endif
}

TArrayView<const uint8> MMappedFile::GetBytes(uint64 Offset, int32 Count) const
{
    ENGINE_CHECKF(Count >= 0 && Offset <= Size && static_cast<uint64>(Count) <= Size - Offset, "Bytes past the end of a file were asked for.");
    return TArrayView<const uint8>(Start + Offset, Count);
}
