#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"

// Writes reflected values as TOML and reads them back. Only values that differ from the
// type's defaults are written, in declaration order, so files stay small, show what was
// changed, and come out the same every time:
//
//     MaxHealth = 250.0
//     Title = "Captain"
//     Spawn.Floor = 9
//     Waypoints = [[0.0, 0.0, 0.0], [400.0, 0.0, 0.0]]
//
//     [[Ship.Weapons]]
//     Mesh = "e8e303ff-1b0c-4b8e-9c55-0d5b0e8d5c71"
//     Damage = 4.0
//
// A struct inside writes its own values with dotted keys. A list of values is an array; a list
// of structs is an array of tables after the table's own keys, each element with the values that
// differ from its type's defaults. Numbers keep every bit: floats are written with the fewest
// digits that read back to the same value. Vectors are arrays, rotations are quaternions
// [X, Y, Z, W], colors are "#RRGGBBAA", asset ids and entity references their GUID text.
//
//     const FStructInfo& Sprite = FReflection::GetStruct<FSpriteComponent>();
//     const FString Text = FPropertyText::Write(Sprite, &Component);
//     TResult<void> Loaded = FPropertyText::Read(Sprite, &Other, Text);
class FPropertyText final
{
public: // Functions
    FPropertyText() = delete;

    /** The values of Object that differ from its type's defaults, one "Key = value" line each. Transient properties are left out, and SaveGame properties unless bForSaveGame. TableName is the table the text goes under, which the headers of lists of structs start with; empty for the top of a document */
    [[nodiscard]] static FString Write(const FStructInfo& Struct, const void* Object, bool bForSaveGame = false, FStringView TableName = "");

    /** The properties of Object, an instance of Struct, whose values differ from those in Base, another instance, written as Write writes them under TableName; a list that differs is written whole. Empty when none differ */
    [[nodiscard]] static FString WriteDifferences(const FStructInfo& Struct, const void* Object, const void* Base, FStringView TableName = "");

    /**
     * Reads values from the table TableName of the TOML text Document, or from the document
     * itself when TableName is empty, into Object. TableName may be a path with dots, such as
     * "Components.Sprite". A value that is missing keeps what Object holds, a list that is there
     * replaces Object's, and a property's old name (Redirect) is read too. A key the type does not
     * have is ignored; with OutUnknownKeys, its path, such as "Meshes[2].Wieght", is added there.
     * Fails when the document is not TOML, the table is missing, or a value has the wrong form,
     * and names the key
     */
    [[nodiscard]] static TResult<void> Read(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName = "", TArray<FString>* OutUnknownKeys = nullptr);

    /** Reads Document as Read does, after every property of Object but the transient ones goes back to its default, so that Object holds only what Document gives */
    [[nodiscard]] static TResult<void> ReadOverDefaults(const FStructInfo& Struct, void* Object, FStringView Document);

    /** A document of one table, TableName, such as [ShipGameSettings], holding the values of Object that differ from its type's defaults */
    [[nodiscard]] static FString WriteDocument(const FStructInfo& Struct, const void* Object, FStringView TableName);

    /** Reads Document, a document of one table, TableName, into Object, as Read reads that table. Fails when the document holds any other table, and names them */
    [[nodiscard]] static TResult<void> ReadDocument(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName, TArray<FString>* OutUnknownKeys = nullptr);

    /** The names of the tables inside the table Under of the TOML text Document, or at its top when Under is empty, sorted, such as the components of an entity's file. None when there is no Under; fails when Under is not a table. With OutOtherKeys, adds there the keys whose values are not tables */
    [[nodiscard]] static TResult<TArray<FString>> GetTableNames(FStringView Document, FStringView Under = "", TArray<FString>* OutOtherKeys = nullptr);

    /** One value of Property as TOML, such as 1.5, [0.0, 2.0], "#FFFFFFFF" or { Weight = 2.0 }: a struct is an inline table of the values that differ from its type's defaults, and a list an array */
    [[nodiscard]] static FString WriteValue(const FPropertyInfo& Property, const void* Value);

    /** The values of Object, an instance of Struct, that differ from its type's defaults, as an inline table such as { Floor = 2 } */
    [[nodiscard]] static FString WriteInlineTable(const FStructInfo& Struct, const void* Object);

    /** Reads one value of Property, written as WriteValue writes it, into Value; a struct reads from an inline table such as { Floor = 2 }. Fails when Text is not such a value, and names the property */
    [[nodiscard]] static TResult<void> ReadValue(const FPropertyInfo& Property, void* Value, FStringView Text);

private:
    /** Writes the properties of Struct in Object that differ from those in Defaults, each key after Prefix, to Out; the lists of structs go to OutSections as arrays of tables under TableName */
    static void WriteProperties(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, FStringView TableName, bool bForSaveGame, FString& Out, FString& OutSections);

    /** Value with the fewest digits that read back to it, always with a decimal point or an exponent, as TOML wants */
    [[nodiscard]] static FString FormatFloat(float Value);

    /** Text as a TOML string, in quotes and with escapes */
    [[nodiscard]] static FString Quote(FStringView Text);
};
