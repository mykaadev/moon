#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Localization/Types/FLanguage.h"

class FTomlNode;

/**
 * Reads and writes .language files: a [Language] table, then a table for each text, sorted by id, so that the changes of two
 * people merge. A translation is on a line of its own, below the source text it was made from
 */
class LLanguageFileLibrary final
{
public: // Functions
    LLanguageFileLibrary() = delete;

    /** Reads the language file Id of Assets; fails when it is missing or damaged */
    [[nodiscard]] static TResult<FLanguage> Load(const class MAssetRegistry& Assets, FAssetId Id);

    /** Reads the code and the name in the language file Id of Assets, without its texts */
    [[nodiscard]] static TResult<FLanguage> LoadHead(const class MAssetRegistry& Assets, FAssetId Id);

    /** Reads Text, the text of a language file; FileName names it in errors */
    [[nodiscard]] static TResult<FLanguage> Parse(FStringView Text, FStringView FileName);

    /** Reads the code and the name in Text, the text of a language file, without its texts */
    [[nodiscard]] static TResult<FLanguage> ParseHead(FStringView Text, FStringView FileName);

    /** The text of a language file that holds Language, under Comment; the order of its texts makes no difference */
    [[nodiscard]] static FString Write(const FLanguage& Language, FStringView Comment = {});

private: // Functions
    /** Reads Table into the reflected Object; Where names it in errors */
    [[nodiscard]] static TResult<void> ReadTable(const struct FStructInfo& Struct, void* Object, const FTomlNode& Table, FStringView Where);

    /** The name of the asset Id of Assets, for errors */
    [[nodiscard]] static FString GetFileName(const class MAssetRegistry& Assets, FAssetId Id);
};
