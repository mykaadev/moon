#pragma once

#include "Commands/CommandsTypes.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommandHistory.h"
#include "CoreMinimal.h"
#include "Modules/MRegistry.h"

// The registry of commands, and the one way to run them: menus, shortcuts, the palette, the
// console and tools all call Run, so they get the same checks and land in the same history.
// An undoable command opens a change in the history titled with its Title, unless one is open
// already, which it then joins. Ids compare as names, so "Entity.Rename" finds "entity.rename"
//
//     FCommandDesc Rename;
//     Rename.Id = "entity.rename";
//     Rename.Title = "Rename Entity";
//     Rename.Run = ...;
//     Commands.Register(Rename);
//     TResult<FCommandResult> Result =
//         Commands.RunLine("entity.rename --entity=Ship --name=Hero", EChangeSource::Console);
class MCommands final : public MRegistry
{
public: // Functions
    /** A registry with no history yet; an undoable command needs one to run */
    MCommands() { bRegistersAfterFreeze = true; }

    /** A registry whose undoable commands record into InHistory */
    explicit MCommands(MCommandHistory& InHistory)
        : History(&InHistory)
    {
        bRegistersAfterFreeze = true;
    }

    MCommands(const MCommands&) = delete;
    MCommands& operator=(const MCommands&) = delete;

    /** Adds a command. Its id must be new; a check failure names both modules otherwise */
    void Register(FCommandDesc Command);

    /** Removes the command with Id, when there is one */
    void Unregister(FStringView Id);

    /** Gives the command Id the keys Shortcut, such as "Ctrl D", or none when empty. False when there is no such
     *  command */
    bool SetShortcut(FStringView Id, FStringView Shortcut);

    /** The command with Id, or null */
    [[nodiscard]] const FCommandDesc* FindCommand(FStringView Id) const;

    /** The commands whose Menus name the extension point Menu, in the order they were registered */
    [[nodiscard]] TArray<const FCommandDesc*> GetMenuCommands(FStringView Menu) const;

    /** Every command, in the order they were registered */
    [[nodiscard]] const TArray<FCommandDesc>& GetCommands() const { return Commands; }

    /** True when the command with Id exists and can run now */
    [[nodiscard]] bool CanRun(FStringView Id) const;

    /** Checks the arguments against the command's inputs, then runs it; an undoable one inside a change of the
     *  history, made by Source */
    TResult<FCommandResult> Run(FStringView Id, const MCommandArguments& Arguments, EChangeSource Source);

    /** Runs a typed line, such as "entity.create --name=Rock" */
    TResult<FCommandResult> RunLine(FStringView Line, EChangeSource Source);

    /** The undo history that undoable commands record into, or null */
    [[nodiscard]] MCommandHistory* GetHistory() const { return History; }

    /** Points the commands at InHistory from now on, such as when a tool makes another open document the active one */
    void SetHistory(MCommandHistory& InHistory) { History = &InHistory; }

    /** A number that grows with each command run, whether it worked or not */
    [[nodiscard]] uint64 GetRunCount() const { return RunCount; }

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
    MCommandHistory* History = nullptr;

    /** The commands, in order */
    TArray<FCommandDesc> Commands;

    /** The index in Commands of each command, by the name hash of its id */
    TMap<uint64, int32> Indices;

    /** The module that registered each command, in the same order */
    TArray<FString> Modules;

    /** How many commands ran */
    uint64 RunCount = 0;

private:
    /** The index in Commands of the command with Id, or -1 */
    [[nodiscard]] int32 FindIndex(FStringView Id) const;

    /** Counts a run and, when one from the editor failed, prints a warning; then hands Result back */
    TResult<FCommandResult> CountRun(FStringView Line, EChangeSource Source, TResult<FCommandResult> Result);
};
