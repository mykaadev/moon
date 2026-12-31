#pragma once

#include "Core/CoreMinimal.h"

// How a line of console output looks
enum class EConsoleTone : uint8
{
    /** Ordinary output */
    Normal,

    /** What the user typed */
    Input,

    /** Less important output, such as lists */
    Muted,

    /** A change that worked */
    Success,

    /** Something to look at */
    Warning,

    /** Something that did not work */
    Error,
};

// One line of console output
struct FConsoleLine final
{
    /** The text */
    FString Text;

    /** How it looks */
    EConsoleTone Tone = EConsoleTone::Normal;
};
