#include "Editor/GraphViews/Tools/MGraphViewsTool.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphViewRegistry.h"

// The most links that the row of a box names
static constexpr int32 MaxNames = 10;

MGraphViewsTool::MGraphViewsTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FCommandDesc Kinds("graph.views", "List Graphs of the Editor");
    Kinds.Category = "Graph";
    Kinds.Description = "Lists the graphs that the editor makes from other data, such as what uses an asset, and what each one shows.";
    Kinds.bReadsOnly = true;
    Kinds.bAnswersList = true;
    Kinds.Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
    {
        return ListKinds();
    };
    RegisterCommand(MoveTemp(Kinds));

    FCommandDesc ShowGraph("graph.view", "List What Is in a Graph of the Editor");
    ShowGraph.Category = "Graph";
    ShowGraph.Description = "Lists the boxes of a graph, with the boxes that each one links to.";
    ShowGraph.Inputs = {FCommandInput::MakeRequired("kind", "graph kind", "A kind that graph.views lists, such as References"),
        FCommandInput::MakeOptional("about", "text", "What the graph is about, such as the name of an asset; left out, what is selected")};
    ShowGraph.bReadsOnly = true;
    ShowGraph.bAnswersList = true;
    ShowGraph.Run = [this](const FCommandArguments& Arguments)
    {
        return Show(Arguments);
    };
    RegisterCommand(MoveTemp(ShowGraph));
}

FCommandResult MGraphViewsTool::ListKinds() const
{
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Kind", "Name", "Description"};
    for (const FGraphViewDesc& Desc : Editor.GetApplication().GetRegistries().GetRegistry<MGraphViewRegistry>().GetAll())
    {
        Table.Rows.Add({FString(Desc.Kind.GetText()), Desc.Label, Desc.Description});
    }
    return Result;
}

TResult<FCommandResult> MGraphViewsTool::Show(const FCommandArguments& Arguments) const
{
    const FString Kind = Arguments.GetArgument("kind");
    const FGraphViewDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MGraphViewRegistry>().FindDesc(FName::FromRuntime(Kind));
    if (Desc == nullptr)
    {
        return MakeError("There is no kind of graph called '{}'. graph.views lists them.", Kind);
    }
    const FString* const About = Arguments.FindArgument("about");
    const TResult<FGraphPicture> Picture = Desc->Make(Editor, About != nullptr ? FStringView(*About) : FStringView());
    ENGINE_RETURN_IF_ERROR(Picture);
    const TArray<FString> Links = DescribeLinks(*Picture);
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Name", "Detail", "Links To", "State", "Id"};
    for (int32 Index = 0; Index < Picture->Nodes.Num(); ++Index)
    {
        const FGraphNodeView& Node = Picture->Nodes[Index];
        Table.Rows.Add({Node.Title, Node.Detail, Links[Index], FString(Node.bBroken ? "Broken" : ""), Node.Id});
    }
    return Result;
}

TArray<FString> MGraphViewsTool::DescribeLinks(const FGraphPicture& Picture)
{
    TArray<TArray<FString>> Names;
    TArray<int32> Counts;
    Names.SetNum(Picture.Nodes.Num());
    Counts.SetNum(Picture.Nodes.Num());
    for (const FGraphLinkView& Link : Picture.Links)
    {
        if (++Counts[Link.From] <= MaxNames)
        {
            Names[Link.From].Add(Picture.Nodes[Link.To].Title);
        }
    }
    TArray<FString> Texts;
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        if (Counts[Index] > MaxNames)
        {
            Names[Index].Add(FString::Format("{} more", Counts[Index] - MaxNames));
        }
        Texts.Add(FString::Join(Names[Index], ", "));
    }
    return Texts;
}
