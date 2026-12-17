#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Input/Data/FInputActionSet.h"

// Reads and writes .input files as an FInputActionSet, and names value types and triggers
class FInputActionFile final
{
public: // Functions
    FInputActionFile() = delete;

    /** Reads the .input asset Id of Assets; fails when missing, not .input, or unparseable */
    [[nodiscard]] static TResult<FInputActionSet> Load(const class MAssetRegistry& Assets, FAssetId Id);

    /** Reads an .input file. FileName is used in error messages */
    [[nodiscard]] static TResult<FInputActionSet> Parse(FStringView Text, FStringView FileName);

    /** Writes Set as .input text under the Comment lines, with only non-default values */
    [[nodiscard]] static FString Write(const FInputActionSet& Set, FStringView Comment);

    /** The comment at the top of the .input text Text, as written there; empty when it has none */
    [[nodiscard]] static FString ReadComment(FStringView Text);

    /** The name of Type as written in files, such as "Axis2D" */
    [[nodiscard]] static FStringView GetTypeName(EInputValueType Type);

    /** The name of Trigger as written in files, such as "Pressed" */
    [[nodiscard]] static FStringView GetTriggerName(EInputTrigger Trigger);

private:
    /** Adds the table TableName to Out: the values of Object that differ from defaults */
    static void WriteTable(FString& Out, const struct FStructInfo& Struct, const void* Object, FStringView TableName);

    /** The name of Value in Enum, or "Unknown" for a value it does not have */
    [[nodiscard]] static FStringView GetEnumName(const struct FEnumInfo& Enum, int64 Value);

    /** The names of the tables inside the table Under of the .input text; fails on parse errors */
    [[nodiscard]] static TResult<TArray<FString>> ReadTableNames(FStringView Text, FStringView FileName, FStringView Under);

    /** Reads the table TableName of the .input text into Desc; fails on a key Desc lacks */
    template <typename DescType>
    [[nodiscard]] static TResult<void> ReadTable(DescType& Desc, FStringView Text, FStringView FileName,
        FStringView TableName, TOptional<FStringView> SubTable);

    /** Checks what the file form cannot, such as input fitting action type */
    [[nodiscard]] static TResult<void> CheckAction(const FInputActionDesc& Action, const FString& Path);
};
