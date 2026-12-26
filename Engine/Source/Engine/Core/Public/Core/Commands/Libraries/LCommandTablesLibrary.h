#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/CoreMinimal.h"
#include "Core/Json/Types/JsonTypes.h"

// The lists that commands answer with: searched and cut as asked, and written for people and tools
class LCommandTablesLibrary final
{
public: // Functions
    LCommandTablesLibrary() = delete;

    /** The inputs that every command with a list takes: search, first and count */
    [[nodiscard]] static TArray<FCommandInput> GetInputs();

    /** Keeps the rows of Result's list that Arguments ask for, and says in its message how many there are */
    static TResult<void> Cut(FCommandResult& Result, const FCommandArguments& Arguments);

    /** Result as text for people: its message, and its list with the columns under each other */
    [[nodiscard]] static FString GetText(const FCommandResult& Result);

    /** Table as JSON: the rows, each an object, and how many the whole list has */
    [[nodiscard]] static TArray<FJsonField> GetJson(const FCommandTable& Table);

private: // Functions
    /** The whole number of at least 1 that the input Name holds, or Default without it */
    [[nodiscard]] static TResult<int32> GetNumber(const FCommandArguments& Arguments, FStringView Name, int32 Default);

    /** One line of cells, each filled up to its column's width */
    [[nodiscard]] static FString MakeLine(TArrayView<const FString> Cells, TArrayView<const int32> Widths);

    /** How many characters Text shows */
    [[nodiscard]] static int32 CountCharacters(FStringView Text);
};
