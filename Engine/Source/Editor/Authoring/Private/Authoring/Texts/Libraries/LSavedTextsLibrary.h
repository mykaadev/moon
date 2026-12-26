#pragma once

#include "Authoring/Texts/Types/FFoundTexts.h"
#include "Core/CoreMinimal.h"

// Finds the texts for players in the engine's saved TOML text: the values of properties marked Localized. Runs on any thread
class LSavedTextsLibrary final
{
public: // Functions
    LSavedTextsLibrary() = delete;

    /** The texts of Text, an entity file; of a prefab instance only what it changes */
    [[nodiscard]] static FFoundTexts FindInObject(FStringView Text, const class MComponentRegistry& Types);

    /** The texts of Text, the data of the asset file File of the type Type */
    [[nodiscard]] static FFoundTexts FindInFile(FStringView Text, FStringView File, const struct FAssetTypeDesc& Type, const class MComponentRegistry& Types);

    /** What a file gives that cannot be read for the reason Message */
    [[nodiscard]] static FFoundTexts MakeUnread(FString Message);

private: // Functions
    /** Adds Value at Place to Found when it is a text, or when nobody knows. Table is the one of an asset type that holds it, or null */
    static void Add(FFoundTexts& Found, const struct FSavedValue& Value, const FTextPlace& Place, const struct FAssetTable* Table);
};
