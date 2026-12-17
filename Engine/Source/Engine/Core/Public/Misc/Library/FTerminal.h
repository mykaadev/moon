#pragma once

#include "Strings/FString.h"
#include "Strings/FStringView.h"
#include "Templates/TOptional.h"

// The terminal a program runs in: lines written to its output or error stream, and lines read
// from its input
//
//     while (const TOptional<FString> Line = FTerminal::ReadLine()) { FTerminal::WriteLine(*Line); }
class FTerminal final
{
public: // Functions
    FTerminal() = delete;

    /** Writes Text and a line break to the output stream, or to the error stream when bError is true, at once */
    static void WriteLine(FStringView Text, bool bError = false);

    /** The next line of the input stream, without its line break; unset once the input ends */
    [[nodiscard]] static TOptional<FString> ReadLine();

    /** Closes the terminal window that Windows opens beside a program started with a double click; one that was there before stays */
    static void CloseOwnWindow();
};
