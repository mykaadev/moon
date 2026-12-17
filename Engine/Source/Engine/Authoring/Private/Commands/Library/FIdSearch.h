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

// Finds the ids in the texts that the engine saves: object files, settings, materials and other TOML. The type that
// declares a field decides: an id in a field for text is text. A field that no known type has, such as one of a module
// that is off, counts when its whole value is an id, so nothing that could break is missed
//
//     const TResult<TArray<FFoundId>> Found = FIdSearch::FindInObject(Text, EPropertyType::AssetId, &Types);
class FIdSearch final
{
public: // Functions
    FIdSearch() = delete;

    /** The ids of the kind Kind, an asset's or an entity's, in Text, an object file; fails when it is not TOML. Types may
     *  be null, and then no type is known */
    [[nodiscard]] static TResult<TArray<FFoundId>> FindInObject(
        FStringView Text, EPropertyType Kind, const class MComponentRegistry* Types);

    /** The asset ids in Text, any other file, whose tables can be settings that Types knows; fails when it is not TOML */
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
