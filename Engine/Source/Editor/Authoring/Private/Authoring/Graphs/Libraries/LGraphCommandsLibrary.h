#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Graphs/Objects/MGraph.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The commands that read and change the graphs in asset files, whatever their kind. Each change is a step that undo takes back
class LGraphCommandsLibrary final
{
public: // Functions
    LGraphCommandsLibrary() = delete;

    /** Registers the commands in Commands */
    static void Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

private: // Functions
    /** Changes a graph as the arguments of a command say. What the command answers */
    using FEdit = TFunction<TResult<FCommandResult>(const FCommandArguments& Arguments, const MGraph& Graph)>;

    /** Registers the commands that only read */
    static void RegisterReading(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** Registers the commands that change nodes and links */
    static void RegisterNodes(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** Registers the commands that change how a graph looks to a person */
    static void RegisterLook(MCommandRegistry& Commands, const FAuthoringCommandContext& Context);

    /** Registers Desc as a command that runs Edit on the graph that its input graph names */
    static void RegisterEdit(MCommandRegistry& Commands, const FAuthoringCommandContext& Context, FCommandDesc Desc, FEdit Edit);

    /** graph.kinds */
    [[nodiscard]] static TResult<FCommandResult> ListKinds(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** graph.types */
    [[nodiscard]] static TResult<FCommandResult> ListTypes(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** graph.show */
    [[nodiscard]] static TResult<FCommandResult> Show(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** graph.check */
    [[nodiscard]] static TResult<FCommandResult> Check(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The other commands, each on the graph it names */
    [[nodiscard]] static TResult<FCommandResult> Add(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Link(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Remove(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Set(const FCommandArguments& Arguments, const MGraph& Graph, const class MAssetRegistry& Assets);
    [[nodiscard]] static TResult<FCommandResult> Move(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Tidy(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Bend(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Comment(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Note(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Group(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Ungroup(const FCommandArguments& Arguments, const MGraph& Graph);
    [[nodiscard]] static TResult<FCommandResult> Paste(const FCommandArguments& Arguments, const MGraph& Graph);

    /** graph.copy */
    [[nodiscard]] static TResult<FCommandResult> Copy(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** The graph that the input graph names */
    [[nodiscard]] static TResult<FAssetEntry> FindGraph(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context);

    /** Splits a node and its pin, such as "3fa2c1d0.Then"; the pin is empty without a dot */
    static void ReadPin(FStringView Text, FString& OutNode, FString& OutPin);

    /** The ids in the input Input, with commas between */
    [[nodiscard]] static TArray<FString> ReadIds(const FCommandArguments& Arguments, FStringView Input);

    /** The two numbers of the input Input, such as [100, 40], or Default without it */
    [[nodiscard]] static TResult<FVector2> ReadPlace(const FCommandArguments& Arguments, FStringView Input, FVector2 Default);

    /** Gives the part Id the id that the input id wants, when there is one. The id it has then */
    [[nodiscard]] static TResult<FString> Name(const FCommandArguments& Arguments, const MGraph& Graph, FString Id);

    /** A free place for a node: to the right of the node From, or below all others in Inside */
    [[nodiscard]] static FVector2 FindFreePlace(const MGraph& Graph, FStringView From, FStringView Inside);
};
