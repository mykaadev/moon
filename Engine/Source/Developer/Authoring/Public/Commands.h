#pragma once

#include "CoreMinimal.h"
#include "Transactions.h"

// One input that a command takes, for help, the palette and checks
struct FCommandInput final
{
    /** The name typed after --, such as "entity" */
    FString Name;

    /** The kind of value, for people and tools, such as "FString" or "FVector" */
    FString Type;

    /** True when the command fails without it */
    bool bRequired = false;

    /** One line about it, such as what it means when left out */
    FString Description{};
};

// One --name=value given to a command
struct FCommandArgument final
{
    /** The name, without the dashes */
    FString Name;

    /** The value, which may be empty */
    FString Value;
};

// The values given to a command, typed as words such as --name=Rock --location=[0, 120, 0]
class FCommandArguments final
{
public: // Functions
    FCommandArguments() = default;

    /**
     * The arguments in Words. A word "--name=value" gives a value, "--name" alone gives
     * "true", and a word without dashes continues the value before it after a space, so
     * values may hold spaces. Fails when the first word has no dashes
     */
    [[nodiscard]] static TResult<FCommandArguments> Parse(TArrayView<const FString> Words);

    /** Sets the value of Name, replacing one given before */
    FCommandArguments& Set(FStringView Name, FStringView Value);

    /** The value of Name, or null when it was not given */
    [[nodiscard]] const FString* Find(FStringView Name) const;

    /** Every argument, in the order they were given */
    [[nodiscard]] const TArray<FCommandArgument>& GetValues() const { return Values; }

    /** The arguments as they would be typed, such as "--name=Rock --speed=2" */
    [[nodiscard]] FString ToString() const;

private: // Variables
    /** The arguments, in order */
    TArray<FCommandArgument> Values;
};

// What a command gives back
struct FCommandResult final
{
    /** One line for people, such as "Created 'Rock'" */
    FString Message{};

    /** The entity that the command made or changed, when it is about one */
    FEntity Entity{};
};

// One run of a command, for the list of recent commands
struct FCommandRecord final
{
    /** When it ran, in seconds on the trace clock (FTrace::Now) */
    double Time = 0.0;

    /** Who ran it */
    EChangeSource Source = EChangeSource::Editor;

    /** The command line, such as "entity.rename --name=Hero" */
    FString Line{};

    /** What it said: its message, or the error */
    FString Result{};

    /** False when it failed */
    bool bSucceeded = true;
};

// A command: something a person, the console or a tool can do by its id, with typed
// inputs. Commands that change the document are undoable: they run inside a transaction
struct FCommandDesc final
{
    /** The id, an area and a verb, such as "entity.create" */
    FString Id;

    /** The name for people, such as "Create Entity" */
    FString Title;

    /** The group in the palette, such as "Entity" */
    FString Category;

    /** One or two sentences about what it does */
    FString Description;

    /** The keys that run it, such as "Ctrl Shift N", or empty */
    FString Shortcut{};

    /** The inputs it takes */
    TArray<FCommandInput> Inputs{};

    /** True when it changes the document, so it lands in the undo history */
    bool bUndoable = false;

    /** True when it removes things, such as entities */
    bool bDestructive = false;

    /** False while the command cannot run, such as Undo with nothing to undo. Null: it always can */
    TFunction<bool()> CanRun{};

    /** Does the work. Inputs are checked before it is called; it checks their values */
    TFunction<TResult<FCommandResult>(const FCommandArguments& Arguments)> Run{};
};

// The registry of commands, and the one way to run them: menus, shortcuts, the palette, the
// console and tools all call Run, so they get the same checks and land in the same history.
// An undoable command opens a transaction titled with its Title, unless one is open already,
// which it then joins
//
//     Commands.Register({.Id = "entity.rename", .Title = "Rename Entity", ..., .Run = ...});
//     TResult<FCommandResult> Result = Commands.RunLine("entity.rename --entity=Ship --name=Hero", EChangeSource::Console);
//
// Owner of:   the registered commands
// Writes:     Register, Unregister, Run, RunLine
// Reads:      Find, GetCommands, CanRun, GetTransactions
// Events:     none
// Uses:       the transactions of the document
// Saved:      nothing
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

    /** Gives the command Id the keys Shortcut, such as "Ctrl D", or none when empty. False when there is no such command */
    bool SetShortcut(FStringView Id, FStringView Shortcut);

    /** The command with Id, or null */
    [[nodiscard]] const FCommandDesc* Find(FStringView Id) const;

    /** Every command, in the order they were registered */
    [[nodiscard]] const TArray<FCommandDesc>& GetCommands() const { return Commands; }

    /** True when the command with Id exists and can run now */
    [[nodiscard]] bool CanRun(FStringView Id) const;

    /** Checks the arguments against the command's inputs, then runs it; an undoable one inside a transaction from Source */
    TResult<FCommandResult> Run(FStringView Id, const FCommandArguments& Arguments, EChangeSource Source);

    /** Runs a typed line, such as "entity.create --name=Rock" */
    TResult<FCommandResult> RunLine(FStringView Line, EChangeSource Source);

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return Transactions; }

    /** The latest runs, the oldest first, at most MaxRecentRuns */
    [[nodiscard]] const TArray<FCommandRecord>& GetRecentRuns() const { return RecentRuns; }

    /** The most runs GetRecentRuns keeps */
    static constexpr int32 MaxRecentRuns = 200;

    /** Command and its inputs as a line to type, such as "entity.create --name=<FString> [--parent=<entity>]" */
    [[nodiscard]] static FString GetUsage(const FCommandDesc& Command);

private: // Variables
    /** The undo history */
    MTransactions& Transactions;

    /** The commands, in order */
    TArray<FCommandDesc> Commands;

    /** The latest runs */
    TArray<FCommandRecord> RecentRuns;

private:
    /** Keeps a run in RecentRuns, and hands Result back */
    TResult<FCommandResult> Remember(FStringView Line, EChangeSource Source, TResult<FCommandResult> Result);
};
