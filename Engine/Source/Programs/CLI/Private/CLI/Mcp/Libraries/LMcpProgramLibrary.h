#pragma once

#include "Core/CoreMinimal.h"

// The command-line program as the server of an AI client, with -Mcp: it takes messages from standard input until that ends
class LMcpProgramLibrary final
{
public: // Functions
    LMcpProgramLibrary() = delete;

    /** Serves the client. The editor that it asks is the one of the project with the content folder ContentDirectory */
    static void Run(FStringView ContentDirectory);
};
