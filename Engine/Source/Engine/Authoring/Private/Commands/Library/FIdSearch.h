#pragma once

#include "CoreMinimal.h"
#include "Reflection/ReflectionTypes.h"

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
class FIdSearch final
{
public: // Functions
    FIdSearch() = delete;

    /** The Kind ids in object Text; fails if it is not TOML; null Types means no type is known */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindInObject(
        FStringView Text, EPropertyType Kind, const class MComponentRegistry* Types);

    /** The asset ids in any other file's Text, using settings Types knows; fails if not TOML */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindInFile(FStringView Text, const class MComponentRegistry* Types);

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
    /** Adds the ids of Table, the components of an entity */
    static void AddComponents(FSearch& Search, const class FTomlNode& Table, const class MComponentRegistry* Types);

    /** Adds the ids of Table at Field, whose values Struct declares; null when no type is known for it */
    static void AddTable(
        FSearch& Search, const class FTomlNode& Table, const FString& Field, const struct FStructInfo* Struct);

    /** Adds the ids of Value at Field, which Property declares; null when no type is known for it */
    static void AddValue(
        FSearch& Search, const class FTomlNode& Value, const FString& Field, const struct FPropertyInfo* Property);

    /** Adds the id that Value is, if it is one */
    static void AddId(FSearch& Search, const class FTomlNode& Value, const FString& Field);
};
