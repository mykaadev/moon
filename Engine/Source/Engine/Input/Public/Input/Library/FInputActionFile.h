#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Input/Data/FInputActionSet.h"

// Reads .input files into an FInputActionSet and writes them, and names value types and triggers as files write them
//
//     TResult<FInputActionSet> Actions = FInputActionFile::Load(Application.GetSubsystem<MAssetRegistry>(), ActionsId);
class FInputActionFile final
{
public: // Functions
    FInputActionFile() = delete;

    /** Reads the .input asset Id of Assets: its contexts, actions and bindings. Fails when it is missing, is not an
     *  .input file, or does not parse */
    [[nodiscard]] static TResult<FInputActionSet> Load(const class MAssetRegistry& Assets, FAssetId Id);

    /** Reads an .input file. FileName is used in error messages */
    [[nodiscard]] static TResult<FInputActionSet> Parse(FStringView Text, FStringView FileName);

    /** Set as the text of an .input file after Comment, the lines at its top: contexts and actions in their order, and only
     *  what differs from the defaults */
    [[nodiscard]] static FString Write(const FInputActionSet& Set, FStringView Comment);

    /** The comment at the top of the .input text Text, as written there; empty when it has none */
    [[nodiscard]] static FString ReadComment(FStringView Text);

    /** The name of Type as written in files, such as "Axis2D" */
    [[nodiscard]] static FStringView GetTypeName(EInputValueType Type);

    /** The name of Trigger as written in files, such as "Pressed" */
    [[nodiscard]] static FStringView GetTriggerName(EInputTrigger Trigger);

private:
    /** Adds the table TableName to Out: the values of Object, an instance of Struct, that differ from its defaults */
    static void WriteTable(FString& Out, const struct FStructInfo& Struct, const void* Object, FStringView TableName);

    /** The name of Value in Enum, or "Unknown" for a value it does not have */
    [[nodiscard]] static FStringView GetEnumName(const struct FEnumInfo& Enum, int64 Value);

    /** The names of the tables inside the table Under of the .input text Text; FileName names the file in errors.
     *  Fails when the text does not parse or a key there is not a table */
    [[nodiscard]] static TResult<TArray<FString>> ReadTableNames(FStringView Text, FStringView FileName, FStringView Under);

    /** Reads the table TableName of the .input text Text into Desc, a context or an action; FileName names the file in
     *  errors. Fails on a key Desc does not have, but the table SubTable inside when it is set */
    template <typename DescType>
    [[nodiscard]] static TResult<void> ReadTable(DescType& Desc, FStringView Text, FStringView FileName,
        FStringView TableName, TOptional<FStringView> SubTable);

    /** Checks what the file's form cannot: each binding of Action has an input that fits the action's type, a Hold
     *  trigger has a time, and a dead zone is in range. Path names the action in errors */
    [[nodiscard]] static TResult<void> CheckAction(const FInputActionDesc& Action, const FString& Path);
};
