#pragma once

#include "CoreMinimal.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"

#include <doctest/doctest.h>

// Prints an FString in a failed check, in place of "{?}"
template <>
struct doctest::StringMaker<FString>
{
    /** The text of Value */
    static doctest::String convert(const FString& Value) { return doctest::String(Value.GetCStr()); }
};

// A new, empty directory in the temporary directory of the system, deleted when this
// object is destroyed
class FTemporaryDirectory final
{
public: // Functions
    /** Constructor */
    FTemporaryDirectory()
        : Path(FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(FFileSystem::CreateDirectories(Path).IsOk());
    }

    /** Deletes the directory and its contents */
    ~FTemporaryDirectory()
    {
        (void)FFileSystem::DeleteDirectoryRecursively(Path);
    }

    FTemporaryDirectory(const FTemporaryDirectory&) = delete;
    FTemporaryDirectory& operator=(const FTemporaryDirectory&) = delete;

    /** The directory */
    [[nodiscard]] const FString& GetPath() const { return Path; }

    /** Writes Text to the file at RelativePath, and creates its directories */
    void WriteFile(FStringView RelativePath, FStringView Text) const
    {
        const FString File = FPath::Combine(Path, RelativePath);
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(File)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(File, Text).IsOk());
    }

private: // Variables
    /** The directory */
    FString Path;
};
