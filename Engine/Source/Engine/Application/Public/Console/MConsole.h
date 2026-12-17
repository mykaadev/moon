#pragma once

#include "Console/ConsoleTypes.h"
#include "CoreMinimal.h"
#include "Settings/MSettings.h"

// The console: it runs commands, and reads and changes settings for the session. Typing a
// setting's name shows its value; the name and a value sets it in the console layer:
//
//     FConsoleCommandDesc GiveOre;
//     GiveOre.Name = "give ore";
//     GiveOre.Arguments = "<count>";
//     GiveOre.Description = "Add ore";
//     GiveOre.bCheat = true;
//     GiveOre.Run = [this](MConsole& Output, TArrayView<const FString> Arguments) { ... };
//     Console.RegisterCommand(MoveTemp(GiveOre));
//     Console.Execute("r.VSync false");
//     Console.Execute("give ore 5");
//
// The console understands help, cvars, reset and clear by itself. The developer overlay
// draws it; this class has no UI
class MConsole final
{
public: // Functions
    /** A console that changes Settings, with its own commands registered */
    explicit MConsole(MSettings& InSettings);

    MConsole(const class MConsole&) = delete;
    class MConsole& operator=(const class MConsole&) = delete;

    /** Adds a command. Its name must be new */
    void RegisterCommand(FConsoleCommandDesc Desc);

    /** Removes the command Name */
    void UnregisterCommand(FStringView Name);

    /** Runs one typed line: a setting's name, a setting's name and a value, or a command and its arguments. Adds it to the history */
    void Execute(FStringView Line);

    /** Adds a line of output */
    void Print(FStringView Text, EConsoleTone Tone = EConsoleTone::Normal);

    /** Prints SuccessText, followed by Result's value when it has one, as a success; or Result's error as an error */
    template <typename ValueType>
    void PrintResult(const TResult<ValueType>& Result, FStringView SuccessText)
    {
        if (Result.IsError())
        {
            Print(Result.GetError().Message, EConsoleTone::Error);
        }
        else if constexpr (std::is_void_v<ValueType>)
        {
            Print(SuccessText, EConsoleTone::Success);
        }
        else
        {
            Print(FString::Format("{} {}", SuccessText, Result.GetValue()), EConsoleTone::Success);
        }
    }

    /** Removes all output */
    void Clear();

    /** The output, oldest first */
    [[nodiscard]] const TArray<FConsoleLine>& GetLines() const { return Lines; }

    /** How many lines were printed since the console started, the dropped and cleared ones included */
    [[nodiscard]] uint64 GetPrintCount() const { return PrintCount; }

    /** The lines typed so far, newest first, without repeats */
    [[nodiscard]] const TArray<FString>& GetHistory() const { return History; }

    /** Commands and settings whose names start with Text, or with Text after a dot, up to MaxCount. Empty once Text has a space */
    [[nodiscard]] TArray<FConsoleSuggestion> GetSuggestions(FStringView Text, int32 MaxCount) const;

    /** The registered commands, sorted by name */
    [[nodiscard]] TArray<const FConsoleCommandDesc*> GetCommands() const;

private:
    /** Adds help, cvars, reset and clear */
    void RegisterOwnCommands();

    /** help: prints the names of Console's commands */
    static void ListCommands(MConsole& Console, TArrayView<const FString> Arguments);

    /** cvars <prefix>: prints the settings whose names start with the prefix, or all of them */
    static void ListSettings(MConsole& Console, TArrayView<const FString> Arguments);

    /** reset <setting>: undoes the console's change to a setting */
    static void ResetSetting(MConsole& Console, TArrayView<const FString> Arguments);

    /** clear: removes Console's output */
    static void ClearOutput(MConsole& Console, TArrayView<const FString> Arguments);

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

    /** How many lines were printed */
    uint64 PrintCount = 0;

    /** The typed lines, newest first */
    TArray<FString> History;
};
