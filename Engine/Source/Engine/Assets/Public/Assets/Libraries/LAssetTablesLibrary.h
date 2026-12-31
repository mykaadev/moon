#pragma once

#include "Assets/Types/FAssetRow.h"
#include "Core/CoreMinimal.h"

/**
 * Tables: asset files that hold other assets as rows. A row is an asset like any other, with its own id.
 * Its path goes through the table as if that was a folder: Content/Items.asset/Iron.asset is the row Iron of Content/Items.asset.
 * LAssetFileLibrary reads and writes such a path like that of a file, so most code need not know about tables
 */
class LAssetTablesLibrary final
{
public: // Functions
    LAssetTablesLibrary() = delete;

    /** True when Path leads to a row inside a table's file */
    [[nodiscard]] static bool IsRow(FStringView Path) { return FindSplit(Path) != IndexNone; }

    /** The file on the disk that holds Path: its table for a row, else Path itself */
    [[nodiscard]] static FString GetFile(FStringView Path);

    /** Path as people see it, where a table is named like a folder: "Rules/Items/Iron.asset" for "Rules/Items.asset/Iron.asset" */
    [[nodiscard]] static FString GetShownPath(FStringView Path);

    /** The rows of the table file Table, in their order */
    [[nodiscard]] static TResult<TArray<FAssetRow>> ReadRows(FStringView Table);

    /** The rows in Data, the data of a table */
    [[nodiscard]] static TArray<FAssetRow> ParseRows(FStringView Data);

    /** The data of a table with Rows */
    [[nodiscard]] static FString WriteRows(TArrayView<const FAssetRow> Rows);

    /** True when there is a row at Path */
    [[nodiscard]] static bool HasRow(FStringView Path);

    /** The text of the row at Path. Any thread may call it: the last tables read are kept, so that reading each row in turn is fast */
    [[nodiscard]] static TResult<FString> ReadRow(FStringView Path);

    /** Gives the row at Path this Text; a new one goes to the end */
    static TResult<void> WriteRow(FStringView Path, FStringView Text);

    /** Writes many rows of the table file Table at once, and adds those that are not there */
    static TResult<void> PutRows(FStringView Table, TArrayView<const FAssetRow> Rows);

    /** Takes the row at Path out of its table */
    static TResult<void> RemoveRow(FStringView Path);

    /** Takes the rows Names out of the table file Table at once, or none when one is not there */
    static TResult<void> RemoveRows(FStringView Table, TArrayView<const FString> Names);

    /** Gives the row at Path the name Name, in its place */
    static TResult<void> RenameRow(FStringView Path, FStringView Name);

private: // Functions
    /** Where the path of the table ends in Path; IndexNone when it leads through none */
    [[nodiscard]] static int32 FindSplit(FStringView Path);

    /** The place in Rows of the row Name, or IndexNone */
    [[nodiscard]] static int32 FindRow(const TArray<FAssetRow>& Rows, FStringView Name);

    /** Reads the table file Table, runs Change on its rows and writes it. One at a time, so that no change of another thread is lost */
    static TResult<void> ChangeRows(FStringView Table, const TFunction<TResult<void>(TArray<FAssetRow>& Rows)>& Change);
};
