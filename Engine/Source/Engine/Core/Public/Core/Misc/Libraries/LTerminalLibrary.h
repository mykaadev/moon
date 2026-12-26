#pragma once

#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Templates/Types/TOptional.h"

// The terminal a program runs in: its output and error lines, and input lines
class LTerminalLibrary final
{
public: // Functions
    LTerminalLibrary() = delete;

    /** Writes Text and a line break to the output stream at once */
    static void WriteLine(FStringView Text, bool bError = false);

    /** The next line of the input stream, without its line break; unset once the input ends */
    [[nodiscard]] static TOptional<FString> ReadLine();

    /** Closes the window Windows opened for a double-clicked program; a pre-existing one stays */
    static void CloseOwnWindow();
};
