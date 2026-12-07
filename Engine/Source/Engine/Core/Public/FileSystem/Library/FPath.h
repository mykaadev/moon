#pragma once

#include "Strings/FString.h"
#include "Strings/FStringView.h"

// Operations on path text. Nothing here touches the disk.
//
// Engine paths are UTF-8 and use '/' as the separator on every platform; Normalize
// converts other separators
class FPath final
{
public: // Functions
    FPath() = delete;

    /** Joins two paths with exactly one '/' between them. Returns Right when Right is absolute */
    [[nodiscard]] static FString Combine(FStringView Left, FStringView Right);

    /** "Content/Maps/Main.scene" gives "Main.scene" */
    [[nodiscard]] static FString GetFileName(FStringView Path);

    /** "Content/Maps/Main.scene" gives "Main" */
    [[nodiscard]] static FString GetBaseFileName(FStringView Path);

    /** "Content/Maps/Main.scene" gives "scene", without the dot. Empty when there is no extension */
    [[nodiscard]] static FString GetExtension(FStringView Path);

    /** "Content/Maps/Main.scene" gives ".scene", with the dot. Empty when there is no extension */
    [[nodiscard]] static FString GetDottedExtension(FStringView Path);

    /** "Content/Maps/Main.scene" gives "Content/Maps". Empty when there is no directory part */
    [[nodiscard]] static FString GetDirectory(FStringView Path);

    /** The path with '/' separators, without "." and "dir/.." parts or duplicate separators */
    [[nodiscard]] static FString Normalize(FStringView Path);

    /** True when the path does not depend on the current directory */
    [[nodiscard]] static bool IsAbsolute(FStringView Path);

    /** The path resolved against the current working directory, then normalized */
    [[nodiscard]] static FString MakeAbsolute(FStringView Path);

    /** The path as people write it, with the user's home folder at its start shown as ~ */
    [[nodiscard]] static FString ToDisplayPath(FStringView Path);
};
