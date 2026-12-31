#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/DataEditor/Types/FDataEditorData.h"

// The data editor: a table of the rows of a data table, or of all files like the open one, and the values of one of them
class LDataEditorLibrary final
{
public: // Functions
    LDataEditorLibrary() = delete;

    /** Reads the open asset again, with every other file of its struct or all its rows */
    static void Read(FDataEditorData& Data, class MEditor& Editor);

    /** Reads again when a file of the table changed on the disk, also while the table did not show */
    static void Refresh(FDataEditorData& Data, class MEditor& Editor);

    /** Finds again what Search and Sort show */
    static void Arrange(FDataEditorData& Data, class MEditor& Editor);

    /** The one in Files whose values show beside the table, or null */
    [[nodiscard]] static FDataEditorFile* FindOpen(FDataEditorData& Data);

    /** Marks the open one as changed */
    static void MarkChanged(FDataEditorData& Data);

    /** Writes the changed one, as a change that undo takes back */
    [[nodiscard]] static TResult<FString> Save(FDataEditorData& Data, class MEditor& Editor);

    /** Makes the open file, or the first row of an empty table, one of the registered struct at Index */
    [[nodiscard]] static TResult<FString> ChooseStruct(FDataEditorData& Data, class MEditor& Editor, int32 Index);

    /** Adds a row, or makes another file of the same struct beside the open one and opens it */
    [[nodiscard]] static TResult<FString> MakeAnother(FDataEditorData& Data, class MEditor& Editor);

    /** Chooses the one at Row of the table that shows, adds it to the chosen ones with bCtrl, or all up to it with bShift */
    static void Press(FDataEditorData& Data, class MEditor& Editor, int32 Row, bool bCtrl, bool bShift);

    /** Chooses the row Name of a table */
    [[nodiscard]] static TResult<void> Select(FDataEditorData& Data, class MEditor& Editor, FStringView Name);

    /** The menu of the chosen ones, or with bAll that of the whole table */
    [[nodiscard]] static TArray<struct FMenuItem> BuildMenu(const FDataEditorData& Data, class MEditor& Editor, bool bAll);

    /** Does Action to the chosen ones; the text to show, if any */
    [[nodiscard]] static TResult<FString> Run(FDataEditorData& Data, class MEditor& Editor, EDataEditorAction Action);

    /** Gives the renamed row the name in NewName */
    [[nodiscard]] static TResult<FString> EndRename(FDataEditorData& Data, class MEditor& Editor);

    /** The rows of the table that show */
    [[nodiscard]] static TArray<struct FPropertyTableRow> GetRows(FDataEditorData& Data, class MEditor& Editor);

private: // Functions
    /** Writes Values into the file Asset, as a change that undo takes back */
    [[nodiscard]] static TResult<FString> Write(class MEditor& Editor, FAssetId Asset, const FStructInfo& Struct, const void* Values);

    /** Chooses only Asset, whose values then show when the tab is a table */
    static void Choose(FDataEditorData& Data, class MEditor& Editor, FAssetId Asset);

    /** Finds what uses the chosen row */
    static void FindRowUsers(FDataEditorData& Data, class MEditor& Editor);

    /** Runs Edit on the rows of the table, as the change Title of its history */
    [[nodiscard]] static TResult<void> ChangeRows(
        FDataEditorData& Data, class MEditor& Editor, FStringView Title, const TFunction<TResult<void>(TArray<struct FAssetRow>& Rows)>& Edit);

    /** The names of the chosen ones, in the order they show */
    [[nodiscard]] static TArray<FString> GetNames(const FDataEditorData& Data);

    /** What a title says of the chosen ones, such as Iron or 3 rows */
    [[nodiscard]] static FString Describe(const FDataEditorData& Data);

    /** The chosen assets as a command takes them */
    [[nodiscard]] static FString GetIds(const FDataEditorData& Data);

    /** Puts the chosen ones, or with bAll all that show, on the clipboard for a spreadsheet */
    [[nodiscard]] static FString Copy(const FDataEditorData& Data, class MEditor& Editor, bool bAll);

    /** Copies the chosen rows, each after itself */
    [[nodiscard]] static TResult<FString> Duplicate(FDataEditorData& Data, class MEditor& Editor);

    /** Moves the chosen rows one place up or down */
    [[nodiscard]] static TResult<FString> MoveRows(FDataEditorData& Data, class MEditor& Editor, bool bDown);

    /** Gives the rows of the table the order that they show in */
    [[nodiscard]] static TResult<FString> KeepOrder(FDataEditorData& Data, class MEditor& Editor);

    /** Deletes the chosen ones; without bAnyway one that something uses first says so */
    [[nodiscard]] static TResult<FString> Delete(FDataEditorData& Data, class MEditor& Editor, bool bAnyway);

    /** Puts every file of the table that the project owns into one new table, and shows that */
    [[nodiscard]] static TResult<FString> Join(const FDataEditorData& Data, class MEditor& Editor);
};
