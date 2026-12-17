#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"

// Writes reflected values as TOML and reads them back, saving only non-default values
class FPropertyText final
{
public: // Functions
    FPropertyText() = delete;

    /** Writes the values of Object that differ from the defaults, one "Key = value" line each */
    [[nodiscard]] static FString Write(const FStructInfo& Struct, const void* Object, bool bForSaveGame = false, FStringView TableName = "");

    /** Writes the properties of Object that differ from those in Base; empty when none differ */
    [[nodiscard]] static FString WriteDifferences(const FStructInfo& Struct, const void* Object, const void* Base, FStringView TableName = "");

    /** Reads values from a TOML table into Object; fails when the document or a value is bad */
    [[nodiscard]] static TResult<void> Read(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName = "", TArray<FString>* OutUnknownKeys = nullptr);

    /** Reads values from the parsed TOML table Table into Object; fails when a value is bad */
    [[nodiscard]] static TResult<void> Read(const FStructInfo& Struct, void* Object, const class FTomlNode& Table, TArray<FString>* OutUnknownKeys = nullptr);

    /** Reads Document after resetting all non-transient properties */
    [[nodiscard]] static TResult<void> ReadOverDefaults(const FStructInfo& Struct, void* Object, FStringView Document);

    /** A document of one table, TableName, holding the values of Object that differ from defaults */
    [[nodiscard]] static FString WriteDocument(const FStructInfo& Struct, const void* Object, FStringView TableName);

    /** Reads a one-table document into Object; fails when it holds any other table */
    [[nodiscard]] static TResult<void> ReadDocument(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName, TArray<FString>* OutUnknownKeys = nullptr);

    /** The sorted names of the tables inside the table Under; fails when Under is not a table */
    [[nodiscard]] static TResult<TArray<FString>> GetTableNames(FStringView Document, FStringView Under = "", TArray<FString>* OutOtherKeys = nullptr);

    /** One value of Property as TOML, such as 1.5, [0.0, 2.0] or { Weight = 2.0 } */
    [[nodiscard]] static FString WriteValue(const FPropertyInfo& Property, const void* Value);

    /** The values of Object that differ from its type's defaults, as an inline table */
    [[nodiscard]] static FString WriteInlineTable(const FStructInfo& Struct, const void* Object);

    /** Reads one value of Property written as WriteValue writes it; fails and names the property */
    [[nodiscard]] static TResult<void> ReadValue(const FPropertyInfo& Property, void* Value, FStringView Text);

private:
    /** Writes the properties of Struct in Object that differ from Defaults, each key after Prefix */
    static void WriteProperties(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, FStringView TableName, bool bForSaveGame, FString& Out, FString& OutSections);

    /** Value with the fewest digits that read back to it, as TOML wants */
    [[nodiscard]] static FString FormatFloat(float Value);

    /** Text as a TOML string, in quotes and with escapes */
    [[nodiscard]] static FString Quote(FStringView Text);
};
