#pragma once

#include "Authoring/Graphs/Objects/MGraph.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/CoreMinimal.h"
#include "Editor/GraphEditor/Types/FGraphEditorData.h"

// What an entry of the graph editor's own menus and its keys do
enum class EGraphEditorAction : uint8
{
    Add,        // Adds a node of the type Value
    Open,       // Shows what lies in the chosen group
    Cut,        // Copies the chosen parts and removes them
    Copy,       // Copies the chosen parts
    Paste,      // Adds what was copied at the mouse
    Duplicate,  // Adds a copy of the chosen parts beside them
    Delete,     // Removes the chosen parts
    Comment,    // Adds a comment around the chosen nodes, or at the mouse
    Group,      // Puts the chosen parts into a group
    Ungroup,    // Takes the chosen group away and keeps what lies in it
    Straighten, // Takes the bends of the chosen link away
    Tidy,       // Places the nodes in columns
    ChooseAll,  // Chooses every box and comment
    ChooseNone, // Chooses nothing
    ShowAll,    // Makes the whole level fit
};

// Reads, changes and saves the graph of an open asset. Every change runs a graph command, as a script or an AI program does
class LGraphEditorLibrary final
{
public: // Functions
    LGraphEditorLibrary() = delete;

    /** Makes the panes that modules have for the kind of the graph */
    static void MakePanes(FGraphEditorData& Data, class MEditor& Editor);

    /** Adds to Out what the panes of modules find wrong with Graph */
    static void Check(class MEditor& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out);

    /** Reads the file and keeps what is chosen as far as it still exists */
    static void Read(FGraphEditorData& Data, class MEditor& Editor);

    /** Writes the changed fields of the part that shows into the file for undo */
    [[nodiscard]] static TResult<FString> Save(FGraphEditorData& Data, class MEditor& Editor);

    /** The graph, to read */
    [[nodiscard]] static MGraph GetGraph(const FGraphEditorData& Data) { return MGraph(*Data.Kind, Data.Values.Get()); }

    /** Chooses the part with the id Name, or else the first node or group called Name, and shows it; an error when there is none */
    [[nodiscard]] static TResult<void> Select(FGraphEditorData& Data, FStringView Name);

    /** Shows what lies in Level, a group or a node, or the top for an empty text */
    static void GoTo(FGraphEditorData& Data, FStringView Level);

    /** Does what a person did in the graph */
    static void Handle(FGraphEditorData& Data, class MEditor& Editor, const FGraphEvent& Event);

    /** Why the link that Link describes cannot be made; empty when it can */
    [[nodiscard]] static FString CheckLink(const FGraphEditorData& Data, const FGraphEvent& Link);

    /** Opens the menu with a search that adds a node for Event */
    static void OpenAddMenu(FGraphEditorData& Data, class MEditor& Editor, const FGraphEvent& Event);

    /** Does what an entry of a menu says; the text to show */
    [[nodiscard]] static TResult<FString> RunItem(FGraphEditorData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** Does Action, with the type of node Value for Add */
    static void Run(FGraphEditorData& Data, class MEditor& Editor, EGraphEditorAction Action, FStringView Value = "");

private: // Functions
    /** One command of a change, with its inputs without the graph */
    struct FStep final
    {
        /** The command and its inputs */
        FStep(FStringView InCommand, FCommandArguments InArguments)
            : Command(InCommand), Arguments(MoveTemp(InArguments))
        {
        }

        /** The id of the command */
        FString Command;

        /** Its inputs */
        FCommandArguments Arguments;
    };

    /** Runs Steps on the graph as one change called Title, until one fails, and chooses the parts that are new after it */
    static void RunSteps(FGraphEditorData& Data, class MEditor& Editor, FStringView Title, const TArray<FStep>& Steps);

    /** Adds a node of the type Type where the menu was opened, with the link that was dropped there */
    static void Add(FGraphEditorData& Data, class MEditor& Editor, FStringView Type);

    /** The menu of the part that was right-clicked */
    static void OpenPartMenu(FGraphEditorData& Data, class MEditor& Editor);

    /** Adds the entries of other modules for Place, such as "Node", to the menu. Subject says what was clicked */
    static void AddExtensions(FGraphEditorData& Data, class MEditor& Editor, FStringView Place, FCommandArguments Subject);

    /** Finds what is wrong with the graph as it is now, makes the picture, and tells the panes */
    static void ShowGraph(FGraphEditorData& Data, class MEditor& Editor);

    /** Makes the picture of the level that shows */
    static void MakePicture(FGraphEditorData& Data);

    /** Adds what a pane makes of a drag that was let go over the graph */
    static void DropOn(FGraphEditorData& Data, class MEditor& Editor, const FGraphEvent& Event);

    /** The ids of every node, comment, group and link */
    [[nodiscard]] static TArray<FString> GetIds(const MGraph& Graph);

    /** The chosen parts that are boxes or comments, with commas between; empty for none */
    [[nodiscard]] static FString GetChosen(const FGraphEditorData& Data, bool bNodesOnly = false);

    /** A copy of the graph, to try a change */
    [[nodiscard]] static MStructObject MakeCopy(const FGraphEditorData& Data);

    /** Place as an input of a command */
    [[nodiscard]] static FString WritePlace(FVector2 Place) { return FString::Format("[{}, {}]", Place.X, Place.Y); }

    /** Node with its pin as an input of a command */
    [[nodiscard]] static FString WritePin(FStringView Node, FStringView Pin)
    {
        return Pin.IsEmpty() ? FString(Node) : FString::Format("{}.{}", Node, Pin);
    }
};
