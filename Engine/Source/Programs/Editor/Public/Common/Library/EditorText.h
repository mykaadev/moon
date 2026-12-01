#pragma once

#include "CoreMinimal.h"

// Text the editor's tools show the same way, such as how long ago something happened
class FEditorText final
{
public: // Functions
    FEditorText() = delete;

    /** How long ago Time was, in seconds of the trace clock, such as "now", "4 min" or "2 h" */
    [[nodiscard]] static FString FormatAge(double Time);
};
