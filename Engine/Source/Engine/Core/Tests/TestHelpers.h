#pragma once

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"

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

// A new empty temporary directory, deleted when this object is destroyed
class MTemporaryDirectory final
{
public: // Functions
    /** Constructor */
    MTemporaryDirectory()
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("EngineTests-{}", FGuid::NewGuid())))
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(Path).IsOk());
    }

    /** Deletes the directory and its contents */
    ~MTemporaryDirectory()
    {
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Path);
    }

    MTemporaryDirectory(const MTemporaryDirectory&) = delete;
    MTemporaryDirectory& operator=(const MTemporaryDirectory&) = delete;

    /** The directory */
    [[nodiscard]] const FString& GetPath() const { return Path; }

private: // Variables
    /** The directory */
    FString Path;
};
