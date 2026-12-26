#include "Authoring/Graphs/Libraries/LGraphCommandsLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphLayoutLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPropertyCommandsLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphFilesLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphTidyLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"

/** The space between a new node and the others */
static constexpr FVector2 NewGap = FVector2(80.0f, 30.0f);

/** The space between a comment and the nodes it goes around: at the sides, and at the top, where its text is */
static constexpr FVector2 CommentGap = FVector2(20.0f, 44.0f);

void LGraphCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    if (Context.GraphKinds != nullptr)
    {
        RegisterReading(Commands, Context);
        RegisterNodes(Commands, Context);
        RegisterLook(Commands, Context);
    }
}

void LGraphCommandsLibrary::RegisterReading(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const auto RegisterList = [&Commands](FCommandDesc Desc)
    {
        Desc.Category = "Graph";
        Desc.bReadsOnly = true;
        Desc.bAnswersList = true;
        Commands.Register(MoveTemp(Desc));
    };
    const FCommandInput Graph = FCommandInput::MakeRequired("graph", "asset", "The graph's name, its path in Content, or its id");

    FCommandDesc Kinds("graph.kinds", "List Kinds of Graphs");
    Kinds.Description = "Lists the kinds of graphs that the engine and the project have. asset.create makes a graph of a kind.";
    Kinds.Run = MCommandRegistry::Bind(&ListKinds, Context);
    RegisterList(MoveTemp(Kinds));

    FCommandDesc Types("graph.types", "List Node Types");
    Types.Description = "Lists the types of nodes that graphs of a kind can have, with their pins.";
    Types.Inputs = {FCommandInput::MakeRequired("kind", "graph kind", "A kind that graph.kinds lists")};
    Types.Run = MCommandRegistry::Bind(&ListTypes, Context);
    RegisterList(MoveTemp(Types));

    FCommandDesc ShowDesc("graph.show", "List What Is in a Graph");
    ShowDesc.Description = "Lists the nodes of a graph with their links, or the values of one part.";
    ShowDesc.Inputs = {Graph, FCommandInput::MakeOptional("part", "part id", "Lists the values of this node, link, comment or group"),
        FCommandInput::MakeOptional("path", "property", "Gives one value of the part, such as Cost")};
    ShowDesc.Run = MCommandRegistry::Bind(&Show, Context);
    RegisterList(MoveTemp(ShowDesc));

    FCommandDesc CheckDesc("graph.check", "Find Problems in a Graph");
    CheckDesc.Description = "Lists what is wrong in a graph, with the node or the link.";
    CheckDesc.Inputs = {Graph};
    CheckDesc.Run = MCommandRegistry::Bind(&Check, Context);
    RegisterList(MoveTemp(CheckDesc));

    FCommandDesc CopyDesc("graph.copy", "Copy Graph Parts");
    CopyDesc.Category = "Graph";
    CopyDesc.Description = "Puts parts of a graph with the links between them on the clipboard, as text.";
    CopyDesc.Inputs = {Graph, FCommandInput::MakeRequired("parts", "part ids", "The nodes, comments and groups, with commas between")};
    CopyDesc.bReadsOnly = true;
    CopyDesc.Run = MCommandRegistry::Bind(&Copy, Context);
    Commands.Register(MoveTemp(CopyDesc));
}

void LGraphCommandsLibrary::RegisterNodes(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Id = FCommandInput::MakeOptional("id", "text", "What names it in the graph; left out, a new id");
    const FCommandInput Inside = FCommandInput::MakeOptional("inside", "part id", "The group or node that it goes into; left out, the top");

    FCommandDesc AddDesc("graph.add", "Add Node");
    AddDesc.Description = "Adds a node to a graph, and links it to another one when that is given.";
    AddDesc.Inputs = {FCommandInput::MakeRequired("type", "node type", "A type that graph.types lists"),
        FCommandInput::MakeOptional("values", "text", "Its values, such as { Cost = 2 }"),
        FCommandInput::MakeOptional("from", "node or pin", "The node that links to it, such as 3fa2c1d0 or 3fa2c1d0.Then"),
        FCommandInput::MakeOptional("at", "vector2", "Its place, such as [100, 40]; left out, a free one"), Id, Inside};
    RegisterEdit(Commands, Context, MoveTemp(AddDesc), &Add);

    FCommandDesc LinkDesc("graph.link", "Link Nodes");
    LinkDesc.Description = "Links two nodes. A pin that takes one link loses its old one.";
    LinkDesc.Inputs = {FCommandInput::MakeRequired("from", "node or pin", "Where it starts, such as 3fa2c1d0.Then; without a pin, the first that fits"),
        FCommandInput::MakeRequired("to", "node or pin", "Where it ends"), Id};
    RegisterEdit(Commands, Context, MoveTemp(LinkDesc), &Link);

    FCommandDesc RemoveDesc("graph.remove", "Remove Graph Parts");
    RemoveDesc.Description = "Removes nodes, links, comments and groups, with what lies in them and the links of the nodes that go.";
    RemoveDesc.Inputs = {FCommandInput::MakeRequired("parts", "part ids", "What to remove, with commas between")};
    RegisterEdit(Commands, Context, MoveTemp(RemoveDesc), &Remove);

    FCommandDesc SetDesc("graph.set", "Set Graph Value");
    SetDesc.Description = "Changes one value of a node, a link, a comment or a group.";
    SetDesc.Inputs = {FCommandInput::MakeRequired("part", "part id", "The node, link, comment or group"),
        FCommandInput::MakeRequired("path", "property", "The property, such as Cost"),
        FCommandInput::MakeRequired("value", "text", "The value as in the file, such as 2 or true")};
    RegisterEdit(Commands, Context, MoveTemp(SetDesc), [Assets = Context.Assets](const FCommandArguments& Arguments, const MGraph& Graph)
    {
        return Set(Arguments, Graph, *Assets);
    });

    FCommandDesc PasteDesc("graph.paste", "Paste Graph Parts");
    PasteDesc.Description = "Adds what graph.copy put on the clipboard, with new ids.";
    PasteDesc.Inputs = {FCommandInput::MakeOptional("text", "text", "What graph.copy gave; left out, the clipboard"),
        FCommandInput::MakeOptional("at", "vector2", "The place of its top left corner; left out, a free one"), Inside};
    RegisterEdit(Commands, Context, MoveTemp(PasteDesc), &Paste);
}

void LGraphCommandsLibrary::RegisterLook(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Parts = FCommandInput::MakeRequired("parts", "part ids", "The nodes, comments and groups, with commas between");
    const FCommandInput Id = FCommandInput::MakeOptional("id", "text", "What names it in the graph; left out, a new id");
    const FCommandInput Inside = FCommandInput::MakeOptional("inside", "part id", "The group or node that it lies in; left out, the top");

    FCommandDesc MoveDesc("graph.move", "Move Graph Parts");
    MoveDesc.Description = "Moves nodes, comments and groups.";
    MoveDesc.Inputs = {Parts, FCommandInput::MakeRequired("by", "vector2", "How far, such as [0, 100] for down")};
    RegisterEdit(Commands, Context, MoveTemp(MoveDesc), &Move);

    FCommandDesc TidyDesc("graph.tidy", "Tidy Graph");
    TidyDesc.Description = "Places the nodes and groups in columns, from left to right along the links. Comments stay around their nodes.";
    TidyDesc.Inputs = {Inside};
    RegisterEdit(Commands, Context, MoveTemp(TidyDesc), &Tidy);

    FCommandDesc BendDesc("graph.bend", "Bend Link");
    BendDesc.Description = "Gives a link the points that it passes. They change nothing when the graph runs.";
    BendDesc.Inputs = {FCommandInput::MakeRequired("link", "link id", "The link"),
        FCommandInput::MakeOptional("points", "vector2 list", "Such as [[100, 40], [300, 40]]; left out, none")};
    RegisterEdit(Commands, Context, MoveTemp(BendDesc), &Bend);

    FCommandDesc CommentDesc("graph.comment", "Add Comment");
    CommentDesc.Description = "Adds a titled box behind the nodes, around those that are given.";
    CommentDesc.Inputs = {FCommandInput::MakeRequired("text", "text", "What it says"),
        FCommandInput::MakeOptional("around", "part ids", "The nodes that it goes around, with commas between"),
        FCommandInput::MakeOptional("at", "vector2", "Its top left corner; left out, around the nodes or a free place"),
        FCommandInput::MakeOptional("size", "vector2", "Its size, such as [400, 200]"), Id, Inside};
    RegisterEdit(Commands, Context, MoveTemp(CommentDesc), &Comment);

    FCommandDesc NoteDesc("graph.note", "Set Note of Node");
    NoteDesc.Description = "Writes a note below a node, or takes it away.";
    NoteDesc.Inputs = {FCommandInput::MakeRequired("node", "node id", "The node"), FCommandInput::MakeOptional("text", "text", "The note; left out, none")};
    RegisterEdit(Commands, Context, MoveTemp(NoteDesc), &Note);

    FCommandDesc GroupDesc("graph.group", "Group Nodes");
    GroupDesc.Description = "Puts nodes into one box, which opens to show them. It changes nothing when the graph runs.";
    GroupDesc.Inputs = {Parts, FCommandInput::MakeOptional("text", "text", "The name of the group; left out, Group"), Id};
    RegisterEdit(Commands, Context, MoveTemp(GroupDesc), &Group);

    FCommandDesc UngroupDesc("graph.ungroup", "Ungroup Nodes");
    UngroupDesc.Description = "Takes a group away and leaves what is in it.";
    UngroupDesc.Inputs = {FCommandInput::MakeRequired("group", "group id", "The group")};
    RegisterEdit(Commands, Context, MoveTemp(UngroupDesc), &Ungroup);
}

void LGraphCommandsLibrary::RegisterEdit(MCommandRegistry& Commands, const FAuthoringCommandContext& Context, FCommandDesc Desc, FEdit Edit)
{
    Desc.Category = "Graph";
    Desc.Inputs.Insert(FCommandInput::MakeRequired("graph", "asset", "The graph's name, its path in Content, or its id"), 0);
    const FString Title = Desc.Title;
    const bool bPastes = Desc.Id == "graph.paste";
    LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Desc), Context,
        [&Commands, Context, Title, bPastes, Edit](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FAssetEntry> Entry = FindGraph(Arguments, Context);
        ENGINE_RETURN_IF_ERROR(Entry);

        // A paste without text takes the clipboard
        FCommandArguments Whole = Arguments;
        if (bPastes && Whole.FindArgument("text") == nullptr && Context.GetClipboard)
        {
            Whole.SetArgument("text", Context.GetClipboard());
        }
        FCommandResult Result;
        ENGINE_RETURN_IF_ERROR(LGraphFilesLibrary::Change(MTransactions::FromCommands(Commands), Context,
            FString::Format("{} in {}", Title, MAssetRegistry::GetDisplayName(*Entry)), *Entry, [&Whole, &Result, &Edit](const MGraph& Graph) -> TResult<void>
        {
            TResult<FCommandResult> Edited = Edit(Whole, Graph);
            ENGINE_RETURN_IF_ERROR(Edited);
            Result = Edited.StealValue();
            return {};
        }));
        return Result;
    });
}

TResult<FCommandResult> LGraphCommandsLibrary::ListKinds([[maybe_unused]] const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Kind", "Name", "Node Types", "Description"};
    for (const FGraphKindDesc& Kind : Context.GraphKinds->GetAll())
    {
        Table.Rows.Add({FString(Kind.Name.GetText()), Kind.Struct->DisplayName, FString::Format("{}", Kind.Values->GetEntries().Num()), Kind.Struct->Tooltip});
    }
    return Result;
}

TResult<FCommandResult> LGraphCommandsLibrary::ListTypes(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const FString& Name = Arguments.GetArgument("kind");
    const FGraphKindDesc* const Kind = Context.GraphKinds->FindDesc(FName::FromRuntime(Name));
    if (Kind == nullptr)
    {
        return MakeError("There is no kind of graph called '{}'. graph.kinds lists them.", Name);
    }

    MStructObject Values = MStructObject(*Kind->Struct);
    const MGraph Graph = MGraph(*Kind, Values.Get());
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Type", "Name", "Category", "Inputs", "Outputs", "Description"};
    for (const FKindEntry& Entry : Kind->Values->GetEntries())
    {
        const TResult<FGraphNodeDesc> Desc = Graph.DescribeType(Entry.Name);
        ENGINE_RETURN_IF_ERROR(Desc);
        TArray<FString> Inputs;
        TArray<FString> Outputs;
        for (const FGraphPin& Pin : Desc->Pins)
        {
            if (Pin.bLinks)
            {
                (Pin.bInput ? Inputs : Outputs).Add(Pin.Name);
            }
        }
        const FStructInfo& Struct = *Entry.Type->Struct;
        Table.Rows.Add({Entry.Name, Struct.DisplayName, Struct.Category, FString::Join(Inputs, ", "), FString::Join(Outputs, ", "), Struct.Tooltip});
    }
    return Result;
}

TResult<FCommandResult> LGraphCommandsLibrary::Show(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = FindGraph(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<MStructObject> Values = LGraphFilesLibrary::Read(Context, *Entry);
    ENGINE_RETURN_IF_ERROR(Values);
    const MGraph Graph = MGraph(**LGraphFilesLibrary::FindKind(Context, *Entry), Values->Get());
    if (const FString* const Id = Arguments.FindArgument("part"))
    {
        const TResult<FGraphPart> Part = Graph.FindPart(*Id);
        ENGINE_RETURN_IF_ERROR(Part);
        return LPropertyCommandsLibrary::Get(*Part->Struct, Part->Object, Arguments.GetArgumentOr("path", ""));
    }

    TMap<FString, TArray<FString>> Links;
    for (int32 Index = 0; Index < Graph.GetLinkCount(); ++Index)
    {
        const FGraphLink& Link = Graph.GetLink(Index);
        const FString From = Link.Out.IsEmpty() ? FString() : FString::Format("{} ", Link.Out);
        const FString To = Link.In.IsEmpty() ? Link.To : FString::Format("{}.{}", Link.To, Link.In);
        const FString Label = Link.Out.IsEmpty() ? Graph.DescribeLink(Index).Label : FString();
        Links.FindOrAdd(Link.From).Add(FString::Format("{}\xE2\x86\x92 {}{}", From, To, Label.IsEmpty() ? FString() : FString::Format(" ({})", Label)));
    }
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Id", "Type", "Name", "Summary", "Links", "Inside", "Note"};
    for (int32 Index = 0; Index < Graph.GetNodeCount(); ++Index)
    {
        const FGraphNode& Node = Graph.GetNode(Index);
        const FGraphNodeDesc Desc = Graph.Describe(Index);
        const FStructInfo* const Struct = Graph.GetValue(Index).GetStruct();
        const FKindEntry* const Type = Struct != nullptr ? Graph.GetKind().Values->FindByStruct(*Struct) : nullptr;
        const TArray<FString>* const Own = Links.Find(Node.Id);
        Table.Rows.Add({Node.Id, Type != nullptr ? Type->Name : FString(), Desc.Title, Desc.Summary,
            Own != nullptr ? FString::Join(*Own, ", ") : FString(), Node.Inside, Node.Note});
    }
    const auto AddParts = [&Table](const auto* Parts, FStringView Type)
    {
        for (int32 Index = 0; Parts != nullptr && Index < Parts->Num(); ++Index)
        {
            const auto& Part = (*Parts)[Index];
            Table.Rows.Add({Part.Id, FString(Type), Part.Text, FString(), FString(), Part.Inside, FString()});
        }
    };
    AddParts(Graph.GetGroups(), "Group");
    AddParts(Graph.GetComments(), "Comment");
    return Result;
}

TResult<FCommandResult> LGraphCommandsLibrary::Check(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = FindGraph(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<MStructObject> Values = LGraphFilesLibrary::Read(Context, *Entry);
    ENGINE_RETURN_IF_ERROR(Values);
    const MGraph Graph = MGraph(**LGraphFilesLibrary::FindKind(Context, *Entry), Values->Get());
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Id", "Problem"};
    for (const FGraphProblem& Problem : LGraphFilesLibrary::FindProblems(Context, Graph))
    {
        Table.Rows.Add({Problem.Part, Problem.Message});
    }
    return Result;
}

TResult<FCommandResult> LGraphCommandsLibrary::Copy(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = FindGraph(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<MStructObject> Values = LGraphFilesLibrary::Read(Context, *Entry);
    ENGINE_RETURN_IF_ERROR(Values);
    const MGraph Graph = MGraph(**LGraphFilesLibrary::FindKind(Context, *Entry), Values->Get());
    const FString Text = Graph.Copy(ReadIds(Arguments, "parts"));
    if (Context.SetClipboard)
    {
        Context.SetClipboard(Text);
    }
    return FCommandResult(Text);
}

TResult<FCommandResult> LGraphCommandsLibrary::Add(const FCommandArguments& Arguments, const MGraph& Graph)
{
    FString From;
    FString Out;
    ReadPin(Arguments.GetArgumentOr("from", ""), From, Out);
    if (!From.IsEmpty() && Graph.FindNode(From) == IndexNone)
    {
        return MakeError("The graph has no node '{}'.", From);
    }

    // It lies beside the node that it is linked to
    const FString Inside = Arguments.GetArgumentOr("inside", From.IsEmpty() ? FString() : Graph.GetNode(Graph.FindNode(From)).Inside);
    const TResult<FVector2> Place = ReadPlace(Arguments, "at", FindFreePlace(Graph, From, Inside));
    ENGINE_RETURN_IF_ERROR(Place);
    const TResult<FString> Made = Graph.AddNode(Arguments.GetArgument("type"), *Place, Inside);
    ENGINE_RETURN_IF_ERROR(Made);
    const TResult<FString> Id = Name(Arguments, Graph, *Made);
    ENGINE_RETURN_IF_ERROR(Id);
    FAnyValue& Value = Graph.GetValue(Graph.FindNode(*Id));
    if (const FString* const Text = Arguments.FindArgument("values"))
    {
        const FTomlNode Table = FTomlNode::ParseValue(*Text);
        if (!Table.IsTable())
        {
            return MakeError("--values must be a table, such as {{ Cost = 2 }}.");
        }
        TArray<FString> Unknown;
        ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::Read(*Value.GetStruct(), Value.GetAddress(), Table, &Unknown));
        if (!Unknown.IsEmpty())
        {
            return MakeError("{} has no property named '{}'.", Value.GetStruct()->DisplayName, Unknown[0]);
        }
    }
    if (!From.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(Graph.AddLinkAnywhere(From, Out, *Id, ""));
    }
    return FCommandResult(FString::Format("Added {} {}.", Value.GetStruct()->DisplayName, *Id));
}

TResult<FCommandResult> LGraphCommandsLibrary::Link(const FCommandArguments& Arguments, const MGraph& Graph)
{
    FString From;
    FString Out;
    FString To;
    FString In;
    ReadPin(Arguments.GetArgument("from"), From, Out);
    ReadPin(Arguments.GetArgument("to"), To, In);
    const TResult<FString> Made = Graph.AddLinkAnywhere(From, Out, To, In);
    ENGINE_RETURN_IF_ERROR(Made);
    const TResult<FString> Id = Name(Arguments, Graph, *Made);
    ENGINE_RETURN_IF_ERROR(Id);
    return FCommandResult(FString::Format("Linked {} to {}. The link is {}.", From, To, *Id));
}

TResult<FCommandResult> LGraphCommandsLibrary::Remove(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const TArray<FString> Ids = ReadIds(Arguments, "parts");
    ENGINE_RETURN_IF_ERROR(Graph.Remove(Ids));
    return FCommandResult(FString::Format("Removed {}.", FString::Join(Ids, ", ")));
}

TResult<FCommandResult> LGraphCommandsLibrary::Set(const FCommandArguments& Arguments, const MGraph& Graph, const MAssetRegistry& Assets)
{
    const FString& Id = Arguments.GetArgument("part");
    const FString& Path = Arguments.GetArgument("path");
    const TResult<FGraphPart> Part = Graph.FindPart(Id);
    ENGINE_RETURN_IF_ERROR(Part);
    const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(*Part->Struct, Part->Object, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (Target->Owner != nullptr && !Target->Property->bEditable)
    {
        return MakeError("{} cannot be edited.", Path);
    }
    const FString Old = LPropertyCommandsLibrary::Write(*Target);
    const TResult<FString> Text = LPropertyCommandsLibrary::ReadWords(Assets, *Target->Property, Arguments.GetArgument("value"));
    ENGINE_RETURN_IF_ERROR(Text);
    ENGINE_RETURN_IF_ERROR(LPropertyCommandsLibrary::Set(*Target, Path, *Text));
    return FCommandResult(FString::Format("Set {} of {}: {} \xE2\x86\x92 {}.", Path, Id, Old, LPropertyCommandsLibrary::Write(*Target)));
}

TResult<FCommandResult> LGraphCommandsLibrary::Move(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const TResult<FVector2> Way = ReadPlace(Arguments, "by", FVector2());
    ENGINE_RETURN_IF_ERROR(Way);
    const TArray<FString> Ids = ReadIds(Arguments, "parts");
    ENGINE_RETURN_IF_ERROR(Graph.Move(Ids, *Way));
    return FCommandResult(FString::Format("Moved {}.", FString::Join(Ids, ", ")));
}

TResult<FCommandResult> LGraphCommandsLibrary::Tidy(const FCommandArguments& Arguments, const MGraph& Graph)
{
    LGraphTidyLibrary::Place(Graph, Arguments.GetArgumentOr("inside", ""));
    return FCommandResult(FString("Placed the nodes in columns."));
}

TResult<FCommandResult> LGraphCommandsLibrary::Bend(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const FString& Id = Arguments.GetArgument("link");
    const int32 Index = Graph.FindLink(Id);
    if (Index == IndexNone)
    {
        return MakeError("The graph has no link '{}'.", Id);
    }
    FGraphLink& Link = Graph.GetLink(Index);
    ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::ReadValue(
        *LReflectionLibrary::FindProperty(LReflectionLibrary::GetStruct<FGraphLink>(), "Bends"), &Link.Bends, Arguments.GetArgumentOr("points", "[]")));
    return FCommandResult(FString::Format("Bent {} at {} points.", Id, Link.Bends.Num()));
}

TResult<FCommandResult> LGraphCommandsLibrary::Comment(const FCommandArguments& Arguments, const MGraph& Graph)
{
    // Around the nodes when there are some
    const TArray<FString> Around = ReadIds(Arguments, "around");
    FString Inside = Arguments.GetArgumentOr("inside", "");
    FVector2 Min;
    FVector2 Max;
    for (int32 Place = 0; Place < Around.Num(); ++Place)
    {
        const int32 Index = Graph.FindNode(Around[Place]);
        if (Index == IndexNone)
        {
            return MakeError("The graph has no node '{}'.", Around[Place]);
        }
        const FGraphNode& Node = Graph.GetNode(Index);
        const FVector2 End = Node.Place + LGraphLayoutLibrary::Place(Graph.Describe(Index)).Size + FVector2(0.0f, Node.Note.IsEmpty() ? 0.0f : LGraphLayoutLibrary::PinHeight);
        Min = Place == 0 ? Node.Place : FVector2(LMathLibrary::Min(Min.X, Node.Place.X), LMathLibrary::Min(Min.Y, Node.Place.Y));
        Max = Place == 0 ? End : FVector2(LMathLibrary::Max(Max.X, End.X), LMathLibrary::Max(Max.Y, End.Y));
        Inside = Node.Inside;
    }
    const bool bAround = !Around.IsEmpty();
    const TResult<FVector2> At = ReadPlace(Arguments, "at", bAround ? Min - CommentGap : FindFreePlace(Graph, "", Inside));
    const TResult<FVector2> Size = ReadPlace(Arguments, "size", bAround ? Max - Min + CommentGap + FVector2(CommentGap.X, CommentGap.X) : FVector2(300.0f, 150.0f));
    ENGINE_RETURN_IF_ERROR(At);
    ENGINE_RETURN_IF_ERROR(Size);
    const TResult<FString> Made = Graph.AddComment(Arguments.GetArgument("text"), *At, *Size, Inside);
    ENGINE_RETURN_IF_ERROR(Made);
    const TResult<FString> Id = Name(Arguments, Graph, *Made);
    ENGINE_RETURN_IF_ERROR(Id);
    return FCommandResult(FString::Format("Added the comment {}.", *Id));
}

TResult<FCommandResult> LGraphCommandsLibrary::Note(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const FString& Id = Arguments.GetArgument("node");
    const int32 Index = Graph.FindNode(Id);
    if (Index == IndexNone)
    {
        return MakeError("The graph has no node '{}'.", Id);
    }
    Graph.GetNode(Index).Note = Arguments.GetArgumentOr("text", "");
    return FCommandResult(FString::Format("{} the note of {}.", Graph.GetNode(Index).Note.IsEmpty() ? "Took away" : "Set", Id));
}

TResult<FCommandResult> LGraphCommandsLibrary::Group(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const TResult<FString> Made = Graph.AddGroup(Arguments.GetArgumentOr("text", "Group"), ReadIds(Arguments, "parts"));
    ENGINE_RETURN_IF_ERROR(Made);
    const TResult<FString> Id = Name(Arguments, Graph, *Made);
    ENGINE_RETURN_IF_ERROR(Id);
    return FCommandResult(FString::Format("Added the group {}.", *Id));
}

TResult<FCommandResult> LGraphCommandsLibrary::Ungroup(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const FString& Id = Arguments.GetArgument("group");
    ENGINE_RETURN_IF_ERROR(Graph.Ungroup(Id));
    return FCommandResult(FString::Format("Took the group {} away.", Id));
}

TResult<FCommandResult> LGraphCommandsLibrary::Paste(const FCommandArguments& Arguments, const MGraph& Graph)
{
    const FString Inside = Arguments.GetArgumentOr("inside", "");
    const TResult<FVector2> Place = ReadPlace(Arguments, "at", FindFreePlace(Graph, "", Inside));
    ENGINE_RETURN_IF_ERROR(Place);
    const TResult<TArray<FString>> Added = Graph.Paste(Arguments.GetArgumentOr("text", ""), *Place, Inside);
    ENGINE_RETURN_IF_ERROR(Added);
    return FCommandResult(FString::Format("Pasted {}.", FString::Join(*Added, ", ")));
}

TResult<FAssetEntry> LGraphCommandsLibrary::FindGraph(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("graph"));
    ENGINE_RETURN_IF_ERROR(Entry);
    ENGINE_RETURN_IF_ERROR(LGraphFilesLibrary::FindKind(Context, *Entry));
    return Entry;
}

void LGraphCommandsLibrary::ReadPin(FStringView Text, FString& OutNode, FString& OutPin)
{
    const int32 Dot = Text.FindChar('.');
    OutNode = FString(Dot == IndexNone ? Text : Text.Left(Dot)).TrimStartAndEnd();
    OutPin = Dot == IndexNone ? FString() : FString(Text.Mid(Dot + 1).TrimStartAndEnd());
}

TArray<FString> LGraphCommandsLibrary::ReadIds(const FCommandArguments& Arguments, FStringView Input)
{
    TArray<FString> Ids;
    for (const FString& Id : Arguments.GetArgumentOr(Input, "").Split(","))
    {
        if (const FString Trimmed = FString(Id.View().TrimStartAndEnd()); !Trimmed.IsEmpty() && !Ids.Contains(Trimmed))
        {
            Ids.Add(Trimmed);
        }
    }
    return Ids;
}

TResult<FVector2> LGraphCommandsLibrary::ReadPlace(const FCommandArguments& Arguments, FStringView Input, FVector2 Default)
{
    const FString* const Text = Arguments.FindArgument(Input);
    if (Text == nullptr)
    {
        return Default;
    }
    const FPropertyInfo& Property = *LReflectionLibrary::FindProperty(LReflectionLibrary::GetStruct<FGraphNode>(), "Place");
    FVector2 Place;
    if (LPropertyTextLibrary::ReadValue(Property, &Place, *Text).IsError())
    {
        return MakeError("--{} must be two numbers, such as [100, 40].", Input);
    }
    return Place;
}

TResult<FString> LGraphCommandsLibrary::Name(const FCommandArguments& Arguments, const MGraph& Graph, FString Id)
{
    const FString* const Wanted = Arguments.FindArgument("id");
    if (Wanted == nullptr)
    {
        return Id;
    }
    ENGINE_RETURN_IF_ERROR(Graph.SetId(Id, *Wanted));
    return *Wanted;
}

FVector2 LGraphCommandsLibrary::FindFreePlace(const MGraph& Graph, FStringView From, FStringView Inside)
{
    const int32 Source = From.IsEmpty() ? IndexNone : Graph.FindNode(From);
    FVector2 Place;
    if (Source != IndexNone)
    {
        Place = Graph.GetNode(Source).Place + FVector2(LGraphLayoutLibrary::Place(Graph.Describe(Source)).Size.X + NewGap.X, 0.0f);
    }
    bool bFirst = true;
    for (int32 Index = 0; Index < Graph.GetNodeCount(); ++Index)
    {
        // Below all others, or below those that are in the way beside the source
        const FGraphNode& Node = Graph.GetNode(Index);
        if (Node.Inside != Inside || (Source != IndexNone && LMathLibrary::Abs(Node.Place.X - Place.X) > NewGap.X))
        {
            continue;
        }
        const float Bottom = Node.Place.Y + LGraphLayoutLibrary::Place(Graph.Describe(Index)).Size.Y + NewGap.Y;
        Place.X = Source == IndexNone ? (bFirst ? Node.Place.X : LMathLibrary::Min(Place.X, Node.Place.X)) : Place.X;
        Place.Y = bFirst && Source == IndexNone ? Bottom : LMathLibrary::Max(Place.Y, Bottom);
        bFirst = false;
    }
    return Place;
}
