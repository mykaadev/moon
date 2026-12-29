#pragma once

#include "Application/Console/Types/ConsoleTypes.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

// The console: runs typed lines, which are commands or read and change settings for the session, and keeps what they said; has no UI
class MConsole final
{
public: // Functions
    /** A console that changes InSettings and runs InCommands, to which it adds its own */
    MConsole(MSettingRegistry& InSettings, MCommandRegistry& InCommands);

    MConsole(const class MConsole&) = delete;
    class MConsole& operator=(const class MConsole&) = delete;

    /** Runs one typed line: a setting, a setting with a value, or a command. Prints it with what it says */
    void Execute(FStringView Line);

    /** Runs a line as Execute does, but gives what it says to the caller and prints nothing */
    [[nodiscard]] TResult<FCommandResult> Run(FStringView Line);

    /** Prints what Result says at the end, when its command goes on after it ran */
    void Follow(const FCommandResult& Result);

    /** Looks once a frame whether the followed commands ended */
    void Update();

    /** True while a followed command goes on */
    [[nodiscard]] bool IsFollowing() const { return !Followed.IsEmpty(); }

    /** Adds a line of output */
    void Print(FStringView Text, EConsoleTone Tone = EConsoleTone::Normal);

    /** Removes all output */
    void Clear();

    /** The output, oldest first */
    [[nodiscard]] const TArray<FConsoleLine>& GetLines() const { return Lines; }

    /** How many lines were printed since the console started, the dropped and cleared ones included */
    [[nodiscard]] uint64 GetPrintCount() const { return PrintCount; }

    /** The lines typed so far, newest first, without repeats */
    [[nodiscard]] const TArray<FString>& GetHistory() const { return History; }

private: // Functions
    /** Adds help, cvars, reset and clear */
    void RegisterOwnCommands();

    /** What a line with the setting Info says: its value, or that it has Value from now on */
    [[nodiscard]] TResult<FCommandResult> RunSetting(const FSettingInfo& Info, FStringView Value);

    /** help: the names of the commands */
    [[nodiscard]] TResult<FCommandResult> ListCommands() const;

    /** cvars: the settings whose names start with Prefix */
    [[nodiscard]] TResult<FCommandResult> ListSettings(FStringView Prefix) const;

    /** reset: undoes the console's change to the setting Name */
    [[nodiscard]] TResult<FCommandResult> ResetSetting(FStringView Name);

private: // Variables
    /** The most output lines kept; older ones are dropped */
    static constexpr int32 MaxLines = 500;

    /** The most typed lines kept */
    static constexpr int32 MaxHistory = 50;

    /** The settings that typed names refer to */
    MSettingRegistry& Settings;

    /** The commands that typed names refer to */
    MCommandRegistry& Commands;

    /** The output, oldest first */
    TArray<FConsoleLine> Lines;

    /** How many lines were printed */
    uint64 PrintCount = 0;

    /** The typed lines, newest first */
    TArray<FString> History;

    /** What gives the result of each command that goes on, oldest first */
    TArray<TFunction<TOptional<TResult<FCommandResult>>()>> Followed;
};
