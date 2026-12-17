#pragma once

#include "CoreMinimal.h"

// Opens a line of code in the code editor that the user chose
class FCodeEditor final
{
public: // Functions
    FCodeEditor() = delete;

    /** Opens the line and tells where; without that editor, the program of the system opens the file */
    static TResult<FString> Open(FStringView CommandLine, FStringView File, int32 Line);

    /** The words of a command line; quotes keep a path with spaces together */
    [[nodiscard]] static TArray<FString> GetWords(FStringView CommandLine);

    /** The name of the editor that a command line starts, empty when there is none */
    [[nodiscard]] static FString GetName(FStringView CommandLine);
};
