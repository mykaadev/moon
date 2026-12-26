#pragma once

#include "Core/CoreMinimal.h"

// Whether what a request changed can be taken back
enum class EAssistantUndo : uint8
{
    /** It left nothing in the undo history, or that was taken back or forgotten */
    Nothing,

    /** Its changes are the newest, so Undo takes back just these */
    Ready,

    /** Something was changed after it, which has to be undone first */
    Covered,
};
