#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Input/Types/FInputActionSet.h"

// Reads and writes .input files as an FInputActionSet, and names value types and triggers
class LInputActionFileLibrary final
{
public: // Functions
    LInputActionFileLibrary() = delete;

    /** Reads the .input asset Id of Assets; fails when missing, not .input, or unparseable */
    [[nodiscard]] static TResult<FInputActionSet> Load(const class MAssetRegistry& Assets, FAssetId Id);

    /** Reads an .input file. FileName is used in error messages */
    [[nodiscard]] static TResult<FInputActionSet> Parse(FStringView Text, FStringView FileName);

    /** Writes Set as .input text under the Comment lines, with only non-default values */
    [[nodiscard]] static FString Write(const FInputActionSet& Set, FStringView Comment);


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
