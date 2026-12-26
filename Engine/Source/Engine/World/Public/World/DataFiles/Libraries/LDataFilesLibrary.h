#pragma once

#include "Core/CoreMinimal.h"

// Data files: TOML text with one table, named after a struct that a module registered
class LDataFilesLibrary final
{
public: // Functions
    LDataFilesLibrary() = delete;

    /** The registered struct whose values Text holds; Name is the file in errors */
    [[nodiscard]] static TResult<const struct FStructInfo*> FindStruct(const class MComponentRegistry& Types, FStringView Text, FStringView Name);

    /** Reads Text into OutValues, an object of Struct; a value that Struct does not have warns */
    [[nodiscard]] static TResult<void> Read(const struct FStructInfo& Struct, void* OutValues, FStringView Text, FStringView Name);

    /** Values as the text of a data file; the comment on top of Before, its old text, stays */
    [[nodiscard]] static FString Write(const struct FStructInfo& Struct, const void* Values, FStringView Before = "");
};
