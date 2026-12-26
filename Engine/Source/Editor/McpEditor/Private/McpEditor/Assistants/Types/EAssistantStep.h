#pragma once

#include "Core/CoreMinimal.h"

// How far one command of a request is
enum class EAssistantStep : uint8
{
    /** It did not run, or not yet */
    Waiting,

    /** It ran */
    Done,

    /** It went wrong */
    Failed,

    /** It ran, and then a command after it went wrong, so its change was taken back */
    TakenBack,
};
