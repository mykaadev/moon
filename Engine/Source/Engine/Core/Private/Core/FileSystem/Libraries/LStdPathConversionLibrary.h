#pragma once

#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

// Converts between engine UTF-8 paths and standard library paths
class LStdPathConversionLibrary final
{
public: // Functions
    LStdPathConversionLibrary() = delete;

    /** Path as a standard library path */
    [[nodiscard]] static std::filesystem::path ToStdPath(FStringView Path)
    {
        const std::u8string_view Utf8(reinterpret_cast<const char8_t*>(Path.GetData()), static_cast<std::size_t>(Path.Len()));
        return std::filesystem::path(Utf8);
    }

    /** Path as an engine path with '/' separators */
    [[nodiscard]] static FString FromStdPath(const std::filesystem::path& Path)
    {
        const std::u8string Utf8 = Path.generic_u8string();
        return FString(reinterpret_cast<const char*>(Utf8.data()), static_cast<int32>(Utf8.size()));
    }
};
