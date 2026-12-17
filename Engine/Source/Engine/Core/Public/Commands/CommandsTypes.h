#pragma once

#include "CoreMinimal.h"
#include "Misc/FGuid.h"

// Who made a change or ran a command
enum class EChangeSource : uint8
{
    /** A person, through the panels, menus and shortcuts of the editor or of a game's developer overlay */
    Editor,

    /** A typed command: the console, or -Exec */
    Console,

    /** A command-line tool, such as <Project>CLI, run by a person, a script or an agent */
    Tool,
};

// One input that a command takes, for help, the palette and checks
//
//     Rename.Inputs.Add(FCommandInput::MakeRequired("name", "text", "The new name"));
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

    /** The number of the entity that the command made or changed, in the world it ran on, when it is about one */
    TOptional<uint32> Entity;

    /** The GUID of the asset that the command made, when it made one */
    FGuid Asset;
};

// One run of a command, as the report of a command file lists it
struct FCommandRecord final
{
    /** When it ran, in seconds on the trace clock (FTrace::Now) */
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

// A command: something a person, the console or a tool can do by its id, with typed
// inputs. Commands that change the document are undoable: they run inside a change of the history
//
//     FCommandDesc Rename("entity.rename", "Rename Entity");
//     Rename.Category = "Entity";
//     Rename.Run = MCommands::Bind(&FEntityCommands::Rename, Context);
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

    /** The id, an area and a verb, such as "entity.create" */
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

    /** True when it removes things, such as entities */
    bool bDestructive = false;

    /** False while the command cannot run, such as Undo with nothing to undo. Null: it always can */
    TFunction<bool()> CanRun{};

    /** Does the work. Inputs are checked before it is called; it checks their values */
    TFunction<TResult<FCommandResult>(const class MCommandArguments& Arguments)> Run{};

    /**
     * The menus that also show it, by their extension point, such as "Outliner.Context" or "MainMenu.Entity". A menu
     * fills the inputs it knows, such as entity, and marks the item as added
     */
    TArray<FString> Menus;
};
