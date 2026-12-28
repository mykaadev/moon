#pragma once

#include "Application/Console/Types/ConsoleTypes.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

// The console: runs commands and reads or changes settings for the session; has no UI
class MConsole final
{
public: // Functions
    /** A console that changes Settings, with its own commands registered */
    explicit MConsole(MSettingRegistry& InSettings);

    MConsole(const class MConsole&) = delete;
    class MConsole& operator=(const class MConsole&) = delete;

    /** Adds a command. Its name must be new */
    void RegisterCommand(FConsoleCommandDesc Desc);

    /** Also runs the commands of Registry, by their ids; null for none. A command of the console with the same name comes first */
    void SetCommands(class MCommandRegistry* Registry) { Shared = Registry; }

    /** Removes the command Name */
    void UnregisterCommand(FStringView Name);

    /** Runs one typed line: a setting, a setting with a value, or a command */
    void Execute(FStringView Line);

    /** Runs a line as Execute does, without a place among the typed ones, and gives what it printed; an error when it printed one */
    [[nodiscard]] TResult<FCommandResult> Run(FStringView Line);

    /** Prints what Result says at the end, when its command goes on after it ran */
    void Follow(const FCommandResult& Result);

    /** Looks once a frame whether the followed commands ended */
    void Update();

    /** True while a followed command goes on */
    [[nodiscard]] bool IsFollowing() const { return !Followed.IsEmpty(); }

    /** Adds a line of output */
    void Print(FStringView Text, EConsoleTone Tone = EConsoleTone::Normal);

    /** Prints SuccessText and Result's value as a success, or its error */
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

    /** The commands of the console itself, sorted by name, without those of SetCommands */
    [[nodiscard]] TArray<const FConsoleCommandDesc*> GetCommands() const;

private:
    /** Runs Text, which is trimmed and not empty */
    void RunText(const FString& Text);

    /** Runs Text as a line of the shared commands, printing its result or error */
    void RunShared(const FString& Text);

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

    /** The command whose name matches the most leading Words, and how many */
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
    MSettingRegistry& Settings;

    /** The commands, by name in lower case */
    TMap<FString, FConsoleCommandDesc> Commands;

    /** The commands of the program that the console runs too, or null */
    MCommandRegistry* Shared = nullptr;

    /** The output, oldest first */
    TArray<FConsoleLine> Lines;

    /** How many lines were printed */
    uint64 PrintCount = 0;

    /** The typed lines, newest first */
    TArray<FString> History;

    /** What gives the result of each command that goes on, oldest first */
    TArray<TFunction<TOptional<TResult<FCommandResult>>()>> Followed;
};
