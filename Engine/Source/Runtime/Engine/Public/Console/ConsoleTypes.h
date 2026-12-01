#pragma once

#include "CoreMinimal.h"

class MConsole;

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

// A command that the console runs, such as "stat fps" or "give ore 5"
struct FConsoleCommandDesc final
{
    /** One or more words, such as "stat fps". The console matches the longest name that the typed words start with */
    FString Name{};

    /** What follows the name, for help, such as "<count>". Empty when the command takes nothing */
    FString Arguments{};

    /** One line about what it does */
    FString Description{};

    /** True for a cheat. Shipping builds refuse it */
    bool bCheat = false;

    /** Runs the command with the words after its name. Prints its result with Console.Print */
    TFunction<void(MConsole& Console, TArrayView<const FString> Arguments)> Run{};
};

// A completion for what the user is typing
struct FConsoleSuggestion final
{
    /** The command or the setting, with its arguments, such as "give ore <count>" */
    FString Label;

    /** The text that completing puts in the input, such as "give ore " */
    FString Completion;

    /** "command", or the type of a setting: "bool", "int", "float", "text" */
    FString Type;

    /** A setting's value; empty for a command */
    FString Value;

    /** One line about it */
    FString Description;
};
