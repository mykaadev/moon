#pragma once

#include "Core/CoreMinimal.h"

// A lock file that one program holds at a time; it is gone when that program ends, however it ends
class MFileLock final
{
public: // Functions
    /** Takes the lock file Path, whose folder must exist; fails while another program holds it */
    [[nodiscard]] static TResult<TUniquePtr<MFileLock>> Create(FStringView Path);

    /** Gives the lock back and removes its file */
    ~MFileLock();

    MFileLock(const MFileLock&) = delete;
    MFileLock& operator=(const MFileLock&) = delete;

private:
    /** Constructor */
    explicit MFileLock(void* InHandle);

private: // Variables
    /** The system's handle of the open file */
    void* Handle = nullptr;
};
