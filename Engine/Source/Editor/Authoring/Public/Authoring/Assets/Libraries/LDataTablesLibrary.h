#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetRow.h"
#include "Core/CoreMinimal.h"

// Changes the rows of data tables, and turns rows into cells of text that a spreadsheet takes and gives
class LDataTablesLibrary final
{
public: // Functions
    LDataTablesLibrary() = delete;

    /** Registers the commands that show and fill a table */
    static void Register(class MCommandRegistry& Commands, const struct FAuthoringCommandContext& Context);

    /** The fields of Struct that are columns, as paths such as "Spawn.MinDepth" */
    [[nodiscard]] static TArray<FString> GetColumns(const struct FStructInfo& Struct);

    /** The value at Path of Object as the text of a cell: an asset by its path, a text without quotation marks */
    [[nodiscard]] static FString GetCell(const class MAssetRegistry& Assets, const struct FStructInfo& Struct, const void* Object, FStringView Path);

    /** Reads the text of a cell into the value at Path of Object. What the cell says already changes nothing */
    [[nodiscard]] static TResult<void> SetCell(
        const class MAssetRegistry& Assets, const struct FStructInfo& Struct, void* Object, FStringView Path, const FString& Text);

    /** Objects, instances of Struct called Names, as text for a spreadsheet: a line with the names of the columns, then a line for each */
    [[nodiscard]] static FString WriteCells(const class MAssetRegistry& Assets, const struct FStructInfo& Struct,
        TArrayView<const FString> Names, TArrayView<const void* const> Objects);

    /** Runs Edit on the rows of the table Table and saves them, as the change Title that undo takes back */
    [[nodiscard]] static TResult<void> Change(class MHistory& History, class MAssetRegistry& Assets, FStringView Title, FAssetId Table,
        const TFunction<TResult<void>(TArray<FAssetRow>& Rows)>& Edit);

    /**
     * Takes the text of a spreadsheet into the table Table, as one change. Its first line names the columns, the first of which is the
     * name of the row; a row of that name changes, and another one is new. Nothing changes when a cell is wrong. Returns what it did
     */
    [[nodiscard]] static TResult<FString> Paste(class MHistory& History, class MAssetRegistry& Assets,
        const class MComponentRegistry& Types, FAssetId Table, FStringView Text);

    /** A new asset of Type with Data, as a row for Rows called Name, or Name_2 when that one is taken */
    [[nodiscard]] static FAssetRow MakeRow(const TArray<FAssetRow>& Rows, FStringView Name, FName Type, FStringView Data);

private: // Functions
    /** Adds the columns of Struct to OutColumns, each with Prefix before it */
    static void AddColumns(TArray<FString>& OutColumns, FStringView Prefix, const struct FStructInfo& Struct);

    /** The column of Struct that a spreadsheet calls Name: its path, or the name that people see */
    [[nodiscard]] static TResult<FString> FindColumn(const struct FStructInfo& Struct, FStringView Name);

    /** Takes the cells of Row, under Columns, into Rows; true when that made a new row */
    [[nodiscard]] static TResult<bool> PasteRow(const class MAssetRegistry& Assets, const struct FStructInfo& Struct, FName Type,
        const TArray<FString>& Columns, const TArray<FString>& Row, TArray<FAssetRow>& Rows);

    /** table.show */
    [[nodiscard]] static TResult<struct FCommandResult> Show(const class FCommandArguments& Arguments, const struct FAuthoringCommandContext& Context);
};
