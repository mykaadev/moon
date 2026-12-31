#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Misc/Types/FGuid.h"

// Who made a change or ran a command
enum class EChangeSource : uint8
{
    /** A person, through the panels, menus and shortcuts of the editor */
    Editor,

    /** A typed command: the console, or -Exec */
    Console,

    /** A command-line tool, such as <Project>CLI, run by a person or a script */
    Tool,

    /** An AI program, through the AI Assistants window */
    Assistant,
};

// One input that a command takes, for help, the palette and checks
struct FCommandInput final
{
    /** An input that the command fails without */
    [[nodiscard]] static FCommandInput MakeRequired(FStringView Name, FStringView Type, FStringView Description)
    {
        FCommandInput Input = MakeOptional(Name, Type, Description);
        Input.bRequired = true;
        return Input;
    }

    /** An input that may be left out */
    [[nodiscard]] static FCommandInput MakeOptional(FStringView Name, FStringView Type, FStringView Description)
    {
        FCommandInput Input;
        Input.Name = FString(Name);
        Input.Type = FString(Type);
        Input.Description = FString(Description);
        return Input;
    }

    /** The name typed after --, such as "entity" */
    FString Name;

    /** The type of value, in words people read, such as "text", "vector" or "entity" */
    FString Type;

    /** True when the command fails without it */
    bool bRequired = false;

    /** One line about it, such as what it means when left out */
    FString Description;
};

// One --name=value given to a command
struct FCommandArgument final
{
    /** The name, without the dashes */
    FString Name;

    /** The value, which may be empty */
    FString Value;
};

// A list or a set of values that a command answers with
struct FCommandTable final
{
    /** The names of the columns, such as "Name" */
    TArray<FString> Columns;

    /** The rows, each with one text for each column */
    TArray<TArray<FString>> Rows;

    /** The place of the first of Rows in the whole list, from 0 */
    int32 First = 0;

    /** How many rows the whole list has, when Rows are only a part of it */
    int32 Total = 0;

    /** True when the last rows matter most, as in a log: then --count without --first gives those */
    bool bNewestLast = false;
};

// What a command gives back
struct FCommandResult final
{
    /** A result that says nothing */
    FCommandResult() = default;

    /** A result that says InMessage */
    explicit FCommandResult(FString InMessage)
        : Message(MoveTemp(InMessage))
    {
    }

    /** A result about the entity InEntity that says InMessage */
    FCommandResult(FString InMessage, uint32 InEntity)
        : Message(MoveTemp(InMessage))
        , Entity(InEntity)
    {
    }

    /** One line for people, such as "Created 'Rock'" */
    FString Message;

    /** The number of the entity that the command made or changed */
    TOptional<uint32> Entity;

    /** The GUID of the asset that the command made, when it made one */
    FGuid Asset;

    /** The list or the values that the command was asked for */
    TOptional<FCommandTable> Table;

    /** The picture that the command took, as a PNG file in memory, or empty */
    TArray<uint8> Picture;

    /** Set when the command goes on after it ran, such as one that waits. Asked once a frame, it gives the real result at the end */
    TFunction<TOptional<TResult<FCommandResult>>()> Later{};
};

// One run of a command, as the report of a command file lists it
struct FCommandRecord final
{
    /** When it ran, in seconds on the trace clock (LTraceLibrary::Now) */
    double Time = 0.0;

    /** Who ran it */
    EChangeSource Source = EChangeSource::Editor;

    /** The command line, such as "entity.rename --name=Hero" */
    FString Line;

    /** What it said: its message, or the error */
    FString Result;

    /** False when it failed */
    bool bSucceeded = true;
};

// A command anyone can run by id with typed inputs; document changes are undoable
struct FCommandDesc final
{
    /** A command without an id yet */
    FCommandDesc() = default;

    /** A command with its id and its name for people */
    FCommandDesc(FStringView InId, FStringView InTitle)
        : Id(InId)
        , Title(InTitle)
    {
    }

    /** The id: an area and a verb, such as "entity.create", or the words that a person types, such as "stat fps" */
    FString Id;

    /** The name for people, such as "Create Entity" */
    FString Title;

    /** The group in the palette, such as "Entity" */
    FString Category;

    /** One or two sentences about what it does */
    FString Description;

    /** The keys that run it, such as "Ctrl Shift N", or empty */
    FString Shortcut;

    /** The inputs it takes */
    TArray<FCommandInput> Inputs;

    /** True when it changes the document, so it lands in the undo history */
    bool bUndoable = false;

    /** The input that names what it changes, such as "graph", when that may have an undo history of its own; or empty */
    FString ChangesInput;

    /** True when it removes things, such as entities */
    bool bDestructive = false;

    /** True for a cheat. Shipping builds refuse it */
    bool bCheat = false;

    /** True when it only answers: it changes nothing in the project, the game or the editor */
    bool bReadsOnly = false;

    /** True when it answers with a list. It then also takes --search, --first and --count */
    bool bAnswersList = false;

    /** False while the command cannot run, such as Undo with nothing to undo. Null: it always can */
    TFunction<bool()> CanRun{};

    /** When it can run, for the one who cannot run it now, such as "while the game is stopped"; or empty */
    FString RunsWhen;

    /** Does the work. Inputs are checked before it is called; it checks their values */
    TFunction<TResult<FCommandResult>(const class FCommandArguments& Arguments)> Run{};

    /** True for a command that comes with the engine; menus mark those of plugins */
    bool bBuiltIn = false;

    /** The menus that also show it, by extension point, such as "Outliner.Context" */
    TArray<FString> Menus;
};
