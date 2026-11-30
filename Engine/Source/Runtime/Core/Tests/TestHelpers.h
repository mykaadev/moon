#pragma once

#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Misc/Guid.h"
#include "Strings/String.h"
#include "Strings/StringView.h"

#include <doctest/doctest.h>

// Prints an FString in a failed check, in place of "{?}"
template <>
struct doctest::StringMaker<FString>
{
    /** The text of Value */
    static doctest::String convert(const FString& Value) { return doctest::String(Value.GetCStr()); }
};

// Prints an FStringView in a failed check, in place of "{?}"
template <>
struct doctest::StringMaker<FStringView>
{
    /** The text of Value */
    static doctest::String convert(FStringView Value) { return doctest::String(Value.GetData(), static_cast<unsigned>(Value.Len())); }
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

private: // Variables
    /** The directory */
    FString Path;
};
