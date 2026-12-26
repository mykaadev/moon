#pragma once

#include "Core/CoreMinimal.h"

// What an AI program may do in the open editor
enum class EAssistantAccess : uint8
{
    Off, // nothing: nobody can connect
    Read, // run the commands that change nothing
    Full, // run every command, as the person can
};
