#pragma once

#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MRegistry.h"

// The command registry and the one way to run them
class MCommandRegistry final : public MRegistry
{
public: // Functions
    /** A registry with no history yet; an undoable command needs one to run */
    MCommandRegistry() { bRegistersAfterFreeze = true; }

    /** A registry whose undoable commands record into InHistory */
    explicit MCommandRegistry(ICommandHistory& InHistory)
        : History(&InHistory)
    {
        bRegistersAfterFreeze = true;
    }

    MCommandRegistry(const MCommandRegistry&) = delete;
    MCommandRegistry& operator=(const MCommandRegistry&) = delete;

    /** Adds a command. Its id must be new; a check failure names both modules otherwise */
    void Register(FCommandDesc Command);

    /** Removes the command with Id, when there is one */
    void Unregister(FStringView Id);

    /** Gives the command Id the keys Shortcut, or none when empty; false when no such command */
    bool SetShortcut(FStringView Id, FStringView Shortcut);

    /** The command with Id, or null */
    [[nodiscard]] const FCommandDesc* FindCommand(FStringView Id) const;

    /** The command that a typed line of Words starts with, or null; an id of several words, such as "stat fps", goes before a shorter one.
     *  OutCount gets how many words the id has */
    [[nodiscard]] const FCommandDesc* FindTyped(TArrayView<const FString> Words, int32& OutCount) const;

    /** The commands whose Menus name the extension point Menu, in the order they were registered */
    [[nodiscard]] TArray<const FCommandDesc*> GetMenuCommands(FStringView Menu) const;

    /** Every command, in the order they were registered */
    [[nodiscard]] const TArray<FCommandDesc>& GetCommands() const { return Commands; }

    /** True when the command with Id exists and can run now */
    [[nodiscard]] bool CanRun(FStringView Id) const;

    /** Checks arguments against the command's inputs and runs it */
    TResult<FCommandResult> Run(FStringView Id, const FCommandArguments& Arguments, EChangeSource Source);

    /** Runs a typed line, such as "entity.create --name=Rock" */
    TResult<FCommandResult> RunLine(FStringView Line, EChangeSource Source);

    /** The undo history that the undoable command that runs now records into; while none runs the usual one, or null */
    [[nodiscard]] ICommandHistory* GetHistory() const { return RunningHistory != nullptr ? RunningHistory : History; }

    /** Points the commands at InHistory from now on */
    void SetHistory(ICommandHistory& InHistory) { History = &InHistory; }

    /** Has Finder tell the history of what a command's ChangesInput names; it gives null for what has none of its own */
    void SetHistoryFinder(TFunction<ICommandHistory*(FStringView Changed)> Finder) { HistoryFinder = MoveTemp(Finder); }

    /** The undo history that Command records into when it runs with Arguments, or null */
    [[nodiscard]] ICommandHistory* FindHistory(const FCommandDesc& Command, const FCommandArguments& Arguments) const;

    /** Who runs the command that runs now, or unset while none runs. Of commands inside each other, the outermost counts */
    [[nodiscard]] TOptional<EChangeSource> GetRunningSource() const { return RunningSource; }

    /** A number that grows with each command run, whether it worked or not */
    [[nodiscard]] uint64 GetRunCount() const { return RunCount; }

    /** A command's Run that calls Method on Runner, which every copy of the Run shares */
    template <typename RunnerType>
    [[nodiscard]] static TFunction<TResult<FCommandResult>(const FCommandArguments&)> Bind(
        const TSharedPtr<RunnerType>& Runner,
        TResult<FCommandResult> (RunnerType::*Method)(const FCommandArguments&))
    {
        return [Runner, Method](const FCommandArguments& Arguments)
        {
            return (Runner.Get()->*Method)(Arguments);
        };
    }

    /** A command's Run that calls Function with a copy of Context */
    template <typename ContextType>
    [[nodiscard]] static TFunction<TResult<FCommandResult>(const FCommandArguments&)> Bind(
        TResult<FCommandResult> (*Function)(const FCommandArguments&, const ContextType&), const ContextType& Context)
    {
        return [Function, Context](const FCommandArguments& Arguments)
        {
            return Function(Arguments, Context);
        };
    }

    /** Command and its inputs as a typed usage line */
    [[nodiscard]] static FString GetUsage(const FCommandDesc& Command);

    /** The input Command may take without a name; null when there is none */
    [[nodiscard]] static const FCommandInput* FindPositionalInput(const FCommandDesc& Command);

private: // Variables
    /** The usual undo history */
    ICommandHistory* History = nullptr;

    /** Finds the history of what a command changes; null when nothing has one of its own */
    TFunction<ICommandHistory*(FStringView Changed)> HistoryFinder{};

    /** The history of the undoable command that runs now; null while none runs */
    ICommandHistory* RunningHistory = nullptr;

    /** The commands, in order */
    TArray<FCommandDesc> Commands;

    /** The index in Commands of each command, by the name hash of its id */
    TMap<uint64, int32> Indices;

    /** The module that registered each command, in the same order */
    TArray<FString> Modules;

    /** Who runs the command that runs now */
    TOptional<EChangeSource> RunningSource;

    /** How many commands ran */
    uint64 RunCount = 0;

private:
    /** The index in Commands of the command with Id, or -1 */
    [[nodiscard]] int32 FindIndex(FStringView Id) const;

    /** Counts a run and, when one from the editor failed, prints a warning; then hands Result back */
    TResult<FCommandResult> CountRun(FStringView Line, EChangeSource Source, TResult<FCommandResult> Result);
};
