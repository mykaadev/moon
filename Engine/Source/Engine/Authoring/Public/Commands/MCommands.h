#pragma once

#include "Commands/CommandsTypes.h"
#include "Commands/MCommandArguments.h"
#include "CoreMinimal.h"
#include "Transactions/MTransactions.h"

// The registry of commands, and the one way to run them: menus, shortcuts, the palette, the
// console and tools all call Run, so they get the same checks and land in the same history.
// An undoable command opens a transaction titled with its Title, unless one is open already,
// which it then joins
//
//     Commands.Register({.Id = "entity.rename", .Title = "Rename Entity", ..., .Run = ...});
//     TResult<FCommandResult> Result =
//         Commands.RunLine("entity.rename --entity=Ship --name=Hero", EChangeSource::Console);
class MCommands final
{
public: // Functions
    /** A registry whose undoable commands record into InTransactions */
    explicit MCommands(MTransactions& InTransactions);

    MCommands(const MCommands&) = delete;
    MCommands& operator=(const MCommands&) = delete;

    /** Adds a command. Its id must be new */
    void Register(FCommandDesc Command);

    /** Removes the command with Id, when there is one */
    void Unregister(FStringView Id);

    /** Gives the command Id the keys Shortcut, such as "Ctrl D", or none when empty. False when there is no such
     *  command */
    bool SetShortcut(FStringView Id, FStringView Shortcut);

    /** The command with Id, or null */
    [[nodiscard]] const FCommandDesc* Find(FStringView Id) const;

    /** The commands whose Menus name the extension point Menu, in the order they were registered */
    [[nodiscard]] TArray<const FCommandDesc*> GetMenuCommands(FStringView Menu) const;

    /** Every command, in the order they were registered */
    [[nodiscard]] const TArray<FCommandDesc>& GetCommands() const { return Commands; }

    /** True when the command with Id exists and can run now */
    [[nodiscard]] bool CanRun(FStringView Id) const;

    /** Checks the arguments against the command's inputs, then runs it; an undoable one inside a transaction from
     *  Source */
    TResult<FCommandResult> Run(FStringView Id, const MCommandArguments& Arguments, EChangeSource Source);

    /** Runs a typed line, such as "entity.create --name=Rock" */
    TResult<FCommandResult> RunLine(FStringView Line, EChangeSource Source);

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return *Transactions; }

    /** Points the commands at InTransactions and its world from now on, such as when a tool makes another open document
     *  the active one */
    void SetTransactions(MTransactions& InTransactions) { Transactions = &InTransactions; }

    /** The latest runs, the oldest first, at most MaxRecentRuns */
    [[nodiscard]] const TArray<FCommandRecord>& GetRecentRuns() const { return RecentRuns; }

    /** A number that grows with each command run, whether it worked or not */
    [[nodiscard]] uint64 GetRunCount() const { return RunCount; }

    /** The most runs GetRecentRuns keeps */
    static constexpr int32 MaxRecentRuns = 200;

    /** A command's Run that calls Method on Runner, which every copy of the Run shares */
    template <typename RunnerType>
    [[nodiscard]] static TFunction<TResult<FCommandResult>(const MCommandArguments&)> Bind(
        const TSharedPtr<RunnerType>& Runner,
        TResult<FCommandResult> (RunnerType::*Method)(const MCommandArguments&))
    {
        return [Runner, Method](const MCommandArguments& Arguments)
        {
            return (Runner.Get()->*Method)(Arguments);
        };
    }

    /** A command's Run that calls Function with a copy of Context */
    template <typename ContextType>
    [[nodiscard]] static TFunction<TResult<FCommandResult>(const MCommandArguments&)> Bind(
        TResult<FCommandResult> (*Function)(const MCommandArguments&, const ContextType&), const ContextType& Context)
    {
        return [Function, Context](const MCommandArguments& Arguments)
        {
            return Function(Arguments, Context);
        };
    }

    /** Command and its inputs as a line to type, the input without a name first, such as
     *  "entity.create [<name>] [--parent=<entity>]" */
    [[nodiscard]] static FString GetUsage(const FCommandDesc& Command);

    /** The input of Command that may be given without its name: its first required one, or else its first input
     *  unless that is a switch; null when there is none */
    [[nodiscard]] static const FCommandInput* FindPositionalInput(const FCommandDesc& Command);

private: // Variables
    /** The undo history */
    MTransactions* Transactions = nullptr;

    /** The commands, in order */
    TArray<FCommandDesc> Commands;

    /** The latest runs */
    TArray<FCommandRecord> RecentRuns;

    /** How many commands ran */
    uint64 RunCount = 0;

private:
    /** Keeps a run in RecentRuns, and hands Result back */
    TResult<FCommandResult> Remember(FStringView Line, EChangeSource Source, TResult<FCommandResult> Result);
};
