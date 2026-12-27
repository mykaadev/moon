#pragma once

#include "Core/CoreMinimal.h"

// A file whose bytes are read as if they were in memory; the operating system loads the parts that are used
class MMappedFile final
{
public: // Functions
    /** The file at Path, which stays open */
    [[nodiscard]] static TResult<TUniquePtr<MMappedFile>> Open(FStringView Path);

    /** Closes it */
    ~MMappedFile();

    MMappedFile(const MMappedFile&) = delete;
    MMappedFile& operator=(const MMappedFile&) = delete;

    /** How many bytes it has */
    [[nodiscard]] uint64 GetSize() const { return Size; }

    /** Count bytes from Offset on; Checks that the file has them */
    [[nodiscard]] TArrayView<const uint8> GetBytes(uint64 Offset, int32 Count) const;

private: // Functions
    /** Constructor */
    MMappedFile() = default;

private: // Variables
    /** The first byte, and how many there are */
    const uint8* Start = nullptr;
    uint64 Size = 0;

    /** What the operating system calls the file and its place in memory */
    void* File = nullptr;
    void* Mapping = nullptr;
};
