#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/DataEditor/Types/FDataEditorData.h"

// The data editor: the values of a file that holds one struct, and a table of all files like it
class LDataEditorLibrary final
{
public: // Functions
    LDataEditorLibrary() = delete;

    /** Reads the open file again, with every other file of its struct */
    static void Read(FDataEditorData& Data, class MEditor& Editor);

    /** Reads again when a file of the table changed on the disk, also while the table did not show */
    static void Refresh(FDataEditorData& Data, class MEditor& Editor);

    /** The open file among the files of the table, or null */
    [[nodiscard]] static FDataEditorFile* FindOpen(FDataEditorData& Data);

    /** Marks the open file as changed */
    static void MarkChanged(FDataEditorData& Data);

    /** Writes the changed file, as a change that undo takes back */
    [[nodiscard]] static TResult<FString> Save(FDataEditorData& Data, class MEditor& Editor);

    /** Makes the open file, which holds nothing yet, one of the registered struct at Index */
    [[nodiscard]] static TResult<FString> ChooseStruct(FDataEditorData& Data, class MEditor& Editor, int32 Index);

    /** Makes another file of the same struct beside the open one, and opens it */
    [[nodiscard]] static TResult<FString> MakeAnother(const FDataEditorData& Data, class MEditor& Editor);

    /** The rows of the table */
    [[nodiscard]] static TArray<struct FPropertyTableRow> GetRows(const FDataEditorData& Data, class MEditor& Editor);

private:
    /** The struct that Text holds, the file of Type called Name */
    [[nodiscard]] static TResult<const FStructInfo*> FindStruct(class MEditor& Editor, FName Type, FStringView Text, FStringView Name);

    /** Writes Values into the file Asset, as a change that undo takes back */
    [[nodiscard]] static TResult<FString> Write(class MEditor& Editor, FAssetId Asset, const FStructInfo& Struct, const void* Values);
};
