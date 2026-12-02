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
//
// A struct inside writes its own values with dotted keys. Numbers keep every bit: floats are
// written with the fewest digits that read back to the same value. Vectors are arrays,
// rotations are quaternions [X, Y, Z, W], colors are "#RRGGBBAA", asset ids and entity
// references their GUID text.
//
//     const FStructInfo& Sprite = FReflection::GetStruct<FSpriteComponent>();
//     const FString Text = FPropertyText::Write(Sprite, &Component);
//     TResult<void> Loaded = FPropertyText::Read(Sprite, &Other, Text);
class FPropertyText final
{
public: // Functions
    FPropertyText() = delete;

    /** The values of Object that differ from its type's defaults, one "Key = value" line each. Transient properties are left out, and SaveGame properties unless bForSaveGame */
    [[nodiscard]] static FString Write(const FStructInfo& Struct, const void* Object, bool bForSaveGame = false);

    /** The properties of Object, an instance of Struct, whose values differ from those in Base, another instance, written as Write writes them; empty when none differ */
    [[nodiscard]] static FString WriteDifferences(const FStructInfo& Struct, const void* Object, const void* Base);

    /**
     * Reads values from the table TableName of the TOML text Document, or from the document
     * itself when TableName is empty, into Object. TableName may be a path with dots, such as
     * "Components.Sprite". A value that is missing keeps what Object
     * holds, a key the type does not have is ignored, and a property's old name (Redirect) is
     * read too. Fails when the document is not TOML, the table is missing, or a value has the
     * wrong form, and names the key
     */
    [[nodiscard]] static TResult<void> Read(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName = "");

    /** The names of the tables inside the table Under of the TOML text Document, or at its top when Under is empty, sorted, such as the components of an entity's file. None when there is no table Under */
    [[nodiscard]] static TResult<TArray<FString>> GetTableNames(FStringView Document, FStringView Under = "");

    /** One value of Property as TOML, such as 1.5, [0.0, 2.0] or "#FFFFFFFF". Not for Struct */
    [[nodiscard]] static FString WriteValue(const FPropertyInfo& Property, const void* Value);

    /** Reads one value of Property, written as WriteValue writes it, into Value; a struct reads from an inline table such as { Floor = 2 }. Fails when Text is not such a value, and names the property */
    [[nodiscard]] static TResult<void> ReadValue(const FPropertyInfo& Property, void* Value, FStringView Text);

private:
    /** Writes the properties of Struct in Object that differ from those in Defaults, each key after Prefix */
    static void WriteProperties(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, bool bForSaveGame, FString& Out);

    /** Value with the fewest digits that read back to it, always with a decimal point or an exponent, as TOML wants */
    [[nodiscard]] static FString FormatFloat(float Value);

    /** Text as a TOML string, in quotes and with escapes */
    [[nodiscard]] static FString Quote(FStringView Text);
};
