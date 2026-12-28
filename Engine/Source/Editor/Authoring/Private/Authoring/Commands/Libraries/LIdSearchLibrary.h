#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/ReflectionTypes.h"

// A field that holds an id
struct FFoundId final
{
    /** The id */
    FGuid Id;

    /** The field, such as "Sprite.Texture", or "Prefab" for the prefab that an instance is made from */
    FString Field;

    /** The name of the object, when the text is an object file */
    FString ObjectName;
};

// Finds ids in the engine's saved TOML text
class LIdSearchLibrary final
{
public: // Functions
    LIdSearchLibrary() = delete;

    /** The Kind ids in object Text; fails if it is not TOML; null Types means no type is known */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindInObject(
        FStringView Text, EPropertyType Kind, const class MComponentRegistry* Types);

    /** The asset ids in any other file's Text, using settings Types knows; fails if not TOML */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindInFile(FStringView Text, const class MComponentRegistry* Types);

    /** The ids that Bytes, which may be a text, name anywhere, each once; faster than the others, but without the fields */
    [[nodiscard]] static TArray<FAssetId> FindAssetIds(TArrayView<const uint8> Bytes);
    [[nodiscard]] static TArray<FAssetId> FindAssetIds(FStringView Text);

private: // Types
    /** What one search looks for, and what it found */
    struct FSearch final
    {
        /** The kind of field that holds the ids */
        EPropertyType Kind = EPropertyType::AssetId;

        /** What was found, each field once */
        TArray<FFoundId> Found;
    };

private: // Functions
    /** Adds the id that Value is, if it is one of the wanted kind or of a kind that is not known */
    static void AddId(FSearch& Search, const struct FSavedValue& Value);

    /** Adds the id that Node at Field is, if it is one */
    static void AddId(FSearch& Search, const class FTomlNode& Node, const FString& Field);
};
