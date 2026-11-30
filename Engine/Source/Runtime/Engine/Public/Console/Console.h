#pragma once

#include "CoreMinimal.h"
#include "Settings/Settings.h"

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

// The console: it runs commands, and reads and changes settings for the session. Typing a
// setting's name shows its value; the name and a value sets it in the console layer:
//
//     Console.RegisterCommand({.Name = "give ore", .Arguments = "<count>", .Description = "Add ore", .bCheat = true,
//         .Run = [this](MConsole& Console, TArrayView<const FString> Arguments) { ... }});
//     Console.Execute("r.VSync false");
//     Console.Execute("give ore 5");
//
// The console understands help, cvars, reset and clear by itself. The developer overlay
// draws it; this class has no UI
//
// Owner of:   the commands, the output lines, the history of typed lines
// Writes:     RegisterCommand, UnregisterCommand, Execute, Print, Clear
// Reads:      GetLines, GetHistory, GetSuggestions, GetCommands
// Events:     none
// Uses:       the settings, for reading and changing values in the console layer
class MConsole final
{
public: // Functions
    /** A console that changes Settings, with its own commands registered */
    explicit MConsole(MSettings& InSettings);

    MConsole(const MConsole&) = delete;
    MConsole& operator=(const MConsole&) = delete;

    /** Adds a command. Its name must be new */
    void RegisterCommand(FConsoleCommandDesc Desc);

    /** Removes the command Name */
    void UnregisterCommand(FStringView Name);

    /** Runs one typed line: a setting's name, a setting's name and a value, or a command and its arguments. Adds it to the history */
    void Execute(FStringView Line);

    /** Adds a line of output */
    void Print(FStringView Text, EConsoleTone Tone = EConsoleTone::Normal);

    /** Removes all output */
    void Clear();

    /** The output, oldest first */
    [[nodiscard]] const TArray<FConsoleLine>& GetLines() const { return Lines; }

    /** The lines typed so far, newest first, without repeats */
    [[nodiscard]] const TArray<FString>& GetHistory() const { return History; }

    /** Commands and settings whose names start with Text, or with Text after a dot, up to MaxCount. Empty once Text has a space */
    [[nodiscard]] TArray<FConsoleSuggestion> GetSuggestions(FStringView Text, int32 MaxCount) const;

    /** The registered commands, sorted by name */
    [[nodiscard]] TArray<const FConsoleCommandDesc*> GetCommands() const;

private:
    /** Adds help, cvars, reset and clear */
    void RegisterOwnCommands();

    /** The command whose name the most leading words of Words match, and how many words that is; null when none matches */
    [[nodiscard]] const FConsoleCommandDesc* FindCommand(TArrayView<const FString> Words, int32& NameWordCount) const;

    /** Prints a setting's value, its default and the layer it comes from */
    void PrintSetting(const FSettingInfo& Info);

    /** The name of a setting type for people, such as "float" */
    [[nodiscard]] static FStringView GetTypeName(ESettingType Type);

private: // Variables
    /** The most output lines kept; older ones are dropped */
    static constexpr int32 MaxLines = 500;

    /** The most typed lines kept */
    static constexpr int32 MaxHistory = 50;

    /** The settings that typed names refer to */
    MSettings& Settings;

    /** The commands, by name in lower case */
    TMap<FString, FConsoleCommandDesc> Commands;

    /** The output, oldest first */
    TArray<FConsoleLine> Lines;

    /** The typed lines, newest first */
    TArray<FString> History;
};
