#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Objects/MStructObject.h"
#include "UI/Types/FUITableSort.h"

// One data asset that the table shows: a file, or a row of a data table
struct FDataEditorFile final
{
    /** The asset */
    FAssetId Asset;

    /** Its name */
    FString Name;

    /** Its data, which Values was read from */
    FString Text;

    /** Its values, with a change that is being made */
    MStructObject Values;

    /** True when it belongs to a module, so its values only show */
    bool bReadOnly = false;
};

// What the menus and the keys of the data editor do
enum class EDataEditorAction : uint8
{
    Open,
    Rename,
    Duplicate,
    Copy,
    CopyAll,
    Paste,
    MoveUp,
    MoveDown,
    KeepOrder,
    MoveOut,
    Join,
    Split,
    Delete,
    DeleteAnyway,
    SelectAll,
};

// The data editor's state. Its library writes it; its view reads it to draw
struct FDataEditorData final
{
    /** The asset whose tab this is: a data asset, or a table */
    FAssetId Tab;

    /** True for a table, whose rows are Files */
    bool bTable = false;

    /** The asset whose values show beside the table: the one of the tab, or the row that was chosen last */
    FAssetId Asset;

    /** The type of Files: a data file, or a type whose files all hold one struct */
    FName Type;

    /** The struct whose values they hold; null while they hold none */
    const FStructInfo* Struct = nullptr;

    /** Why there are no values to show; empty when there are, or nothing is held yet */
    FString Problem;

    /** The rows of the table in their order, or every file of the same type and struct by name */
    TArray<FDataEditorFile> Files;

    /** The places in Files of the ones that show, in the order they show */
    TArray<int32> Shown;

    /** What is searched for, and the column that sorts them */
    FString Search;
    FUITableSort Sort;

    /** The chosen ones, and where a range of them starts */
    TArray<FAssetId> Selected;
    FAssetId RangeStart;

    /** What a rename changes, and the name so far. bFocusName is true until its field has the keyboard */
    FAssetId Renamed;
    FString NewName;
    bool bFocusName = false;

    /** The name of a new row, which is chosen once it is there */
    FString NewRow;

    /** What uses the chosen row */
    FAssetUsers Users;

    /** What a delete would break, until it is answered; empty for nothing */
    FString Breaks;

    /** The one in Files with a change that is not saved yet, or IndexNone */
    int32 Changed = IndexNone;

    /** The registry's change count when the table last looked for changed files */
    uint64 SeenChanges = 0;
};
