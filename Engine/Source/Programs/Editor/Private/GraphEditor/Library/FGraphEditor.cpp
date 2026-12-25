#include "GraphEditor/Library/FGraphEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "EditorRegistries/MGraphPanes.h"
#include "Graphs/Library/FGraphLayout.h"
#include "Graphs/Library/FGraphFiles.h"
#include "Graphs/Library/FGraphLevels.h"
#include "MEditor.h"
#include "Menus/Library/FMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Modules/MRegistries.h"
#include "Reflection/Library/FPropertyIds.h"
#include "Reflection/Library/FReflection.h"
#include "Transactions/MScopedTransaction.h"

// How far a copy lies from what it was made of
static constexpr FVector2 CopyWay = FVector2(24.0f, 24.0f);

/** True when Desc is for the graphs of Kind, or of a type that Kind is a kind of. A pane for no type is for all */
static bool IsFor(const FGraphPaneDesc& Desc, FName Kind, const MEditor& Editor)
{
    return Desc.Kind.IsEmpty() || Editor.GetApplication().GetRegistries().GetRegistry<MAssetTypes>().IsA(Kind, Desc.Kind);
}

void FGraphEditor::MakePanes(FGraphEditorData& Data, MEditor& Editor)
{
    if (Data.Kind == nullptr)
    {
        return;
    }
    for (const FGraphPaneDesc& Desc : Editor.GetApplication().GetRegistries().GetRegistry<MGraphPanes>().GetAll())
    {
        TUniquePtr<MGraphPane> Made = Desc.Create && IsFor(Desc, Data.Kind->Name, Editor) ? Desc.Create(Editor, Data.Asset) : nullptr;
        if (Made.IsValid())
        {
            FGraphEditorPane& Pane = Data.Panes.Emplace();
            Pane.Title = Desc.Title;
            Pane.Pane = MoveTemp(Made);
        }
    }
    ShowGraph(Data, Editor);
}

void FGraphEditor::Check(MEditor& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out)
{
    for (const FGraphPaneDesc& Desc : Editor.GetApplication().GetRegistries().GetRegistry<MGraphPanes>().GetAll())
    {
        if (Desc.Check && IsFor(Desc, Graph.GetKind().Name, Editor))
        {
            Desc.Check(Editor, Graph, Out);
        }
    }
}

void FGraphEditor::Read(FGraphEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    Data.bChanged = false;
    Data.Edited.Clear();
    if (Entry == nullptr)
    {
        Data.Problem = "The asset is gone.";
        return;
    }
    Data.bReadOnly = MAssetRegistry::CheckCanChange(*Entry).IsError();
    const TResult<const FGraphKindDesc*> Kind = FGraphFiles::FindKind(Editor.GetAuthoringContext(), *Entry);
    TResult<MStructObject> Values = FGraphFiles::Read(Editor.GetAuthoringContext(), *Entry);
    Data.Problem = Values.IsError() ? Values.GetError().Message : FString();
    if (Values.IsError() || Kind.IsError())
    {
        return;
    }
    Data.Kind = *Kind;
    Data.Values = Values.StealValue();
    const TArray<FString> Ids = GetIds(GetGraph(Data));
    (void)Data.View.Chosen.RemoveAll([&Ids](const FString& Id)
    {
        return !Ids.Contains(Id);
    });
    Data.Shown = Ids.Contains(Data.Shown) ? Data.Shown : FString();
    if (!Data.Level.IsEmpty() && !Ids.Contains(Data.Level))
    {
        GoTo(Data, "");
    }
    ShowGraph(Data, Editor);
}

TResult<FString> FGraphEditor::Save(FGraphEditorData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }

    // Only the part that shows on the side and the nodes with a new value in their boxes can have changed
    const TResult<void> Saved = FGraphFiles::Change(Editor.GetTransactions(), Editor.GetAuthoringContext(), "", *Entry, [&Data](const MGraph& Graph) -> TResult<void>
    {
        const MGraph Own = GetGraph(Data);
        TArray<FString> Parts = Data.Edited;
        if (!Data.Shown.IsEmpty())
        {
            (void)Parts.AddUnique(Data.Shown);
        }
        for (const FPropertyInfo& Property : Data.Kind->Struct->Properties)
        {
            if (Property.bEditable)
            {
                FReflection::Copy(Property, Graph.GetObject(), Data.Values.Get());
            }
        }
        for (const FString& Id : Parts)
        {
            const TResult<FGraphPart> From = Own.FindPart(Id);
            const TResult<FGraphPart> To = Graph.FindPart(Id);
            ENGINE_RETURN_IF_ERROR(From);
            ENGINE_RETURN_IF_ERROR(To);
            FReflection::CopyShared(*To->Struct, To->Object, *From->Struct, From->Object);
            if (const int32 Node = Graph.FindNode(Id); Node != IndexNone)
            {
                Graph.GetNode(Node).Note = Own.GetNode(Own.FindNode(Id)).Note;
            }
        }
        return {};
    });

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    ENGINE_RETURN_IF_ERROR(Saved);
    return FString();
}

TResult<void> FGraphEditor::Select(FGraphEditorData& Data, FStringView Name)
{
    if (Data.Kind == nullptr)
    {
        return MakeError("{}", Data.Problem);
    }
    const MGraph Graph = GetGraph(Data);
    const TArray<FString> Ids = GetIds(Graph);
    FString Id = Ids.Contains(FString(Name)) ? FString(Name) : FString();
    for (int32 Index = 0; Index < Ids.Num() && Id.IsEmpty(); ++Index)
    {
        Id = FGraphLevels::GetName(Graph, Ids[Index]) == Name ? Ids[Index] : FString();
    }
    if (Id.IsEmpty())
    {
        return MakeError("The graph has no part called '{}'.", Name);
    }
    if (const FString Level = FGraphLevels::GetLevel(Graph, Id); Level != Data.Level)
    {
        GoTo(Data, Level);
    }
    Data.View.Chosen = {Id};
    Data.View.Found = Id;
    Data.View.bGoToFound = true;
    return {};
}

void FGraphEditor::GoTo(FGraphEditorData& Data, FStringView Level)
{
    Data.Level = FString(Level);
    Data.View = FGraphViewState();
    MakePicture(Data);
}

void FGraphEditor::Handle(FGraphEditorData& Data, MEditor& Editor, const FGraphEvent& Event)
{
    switch (Event.Type)
    {
    case EGraphEvent::None:
        break;
    case EGraphEvent::Open:
        if (const FGraphNodeView* const Node = Data.Picture.Nodes.FindByPredicate([&Event](const FGraphNodeView& Each) { return Each.Id == Event.Id; });
            Node != nullptr && Node->bOpens)
        {
            GoTo(Data, FString(Event.Id));
        }
        else if (Node != nullptr && Node->bUnfolds)
        {
            if (Data.Unfolded.Remove(Event.Id) == 0)
            {
                Data.Unfolded.Add(Event.Id);
            }
            MakePicture(Data);
        }
        break;
    case EGraphEvent::Add:
    case EGraphEvent::AddLinked:
        OpenAddMenu(Data, Editor, Event);
        break;
    case EGraphEvent::Link:
        RunSteps(Data, Editor, "Link Nodes", {FStep("graph.link", MCommandArguments().SetArgument("from", WritePin(Event.From, Event.Out)).SetArgument("to", WritePin(Event.To, Event.In)))});
        break;
    case EGraphEvent::Move:
        RunSteps(Data, Editor, "Move Graph Parts", {FStep("graph.move", MCommandArguments().SetArgument("parts", FString::Join(Event.Ids, ",")).SetArgument("by", WritePlace(Event.Place)))});
        break;
    case EGraphEvent::Bend:
    {
        TArray<FString> Points;
        for (const FVector2& Bend : Event.Bends)
        {
            Points.Add(WritePlace(Bend));
        }
        RunSteps(Data, Editor, "Bend Link", {FStep("graph.bend", MCommandArguments().SetArgument("link", Event.Id).SetArgument("points", FString::Format("[{}]", FString::Join(Points, ", "))))});
        break;
    }
    case EGraphEvent::Resize:
        RunSteps(Data, Editor, "Resize Comment",
            {FStep("graph.set", MCommandArguments().SetArgument("part", Event.Id).SetArgument("path", "Size").SetArgument("value", WritePlace(Event.Place)))});
        break;
    case EGraphEvent::Drop:
        DropOn(Data, Editor, Event);
        break;
    case EGraphEvent::Menu:
        Data.Pending = Event;
        if (Event.Id.IsEmpty())
        {
            OpenAddMenu(Data, Editor, Event);
        }
        else
        {
            OpenPartMenu(Data, Editor);
        }
        break;
    }
}

FString FGraphEditor::CheckLink(const FGraphEditorData& Data, const FGraphEvent& Link)
{
    // Tried on a copy, as a link to a box takes the first pin that fits
    const MStructObject Copy = MakeCopy(Data);
    const TResult<FString> Made = MGraph(*Data.Kind, Copy.Get()).AddLinkAnywhere(Link.From, Link.Out, Link.To, Link.In);
    return Made.IsError() ? Made.GetError().Message : FString();
}

void FGraphEditor::OpenAddMenu(FGraphEditorData& Data, MEditor& Editor, const FGraphEvent& Event)
{
    if (Data.bReadOnly)
    {
        return;
    }
    Data.Pending = Event;
    Data.Menu.Clear();
    Data.bOpenMenu = true;
    Data.bSearchMenu = true;
    TArray<const FKindEntry*> Types;
    for (const FKindEntry& Entry : Data.Kind->Values->GetEntries())
    {
        Types.Add(&Entry);
    }
    Types.StableSort([](const FKindEntry* A, const FKindEntry* B)
    {
        const FStructInfo& First = *A->Type->Struct;
        const FStructInfo& Second = *B->Type->Struct;
        return First.Category != Second.Category ? First.Category < Second.Category : First.DisplayName < Second.DisplayName;
    });

    // Only the types that this level takes, and after a link was dropped only those that it can join
    const bool bLinked = Event.Type == EGraphEvent::AddLinked;
    const MStructObject Copy = MakeCopy(Data);
    const MGraph Graph = MGraph(*Data.Kind, Copy.Get());
    FString Section;
    for (const FKindEntry* const Entry : Types)
    {
        if (bLinked || Data.Kind->CanAdd != nullptr)
        {
            const TResult<FString> Added = Graph.AddNode(Entry->Name, FVector2(), Data.Level);
            const bool bFits = Added.IsOk()
                && (!bLinked || Graph.AddLinkAnywhere(Event.From.IsEmpty() ? *Added : Event.From, Event.Out, Event.To.IsEmpty() ? *Added : Event.To, Event.In).IsOk());
            if (!bFits)
            {
                continue;
            }
        }
        const FStructInfo& Struct = *Entry->Type->Struct;
        const FString Category = Struct.Category.IsEmpty() ? FString("Nodes") : Struct.Category;
        if (Category != Section)
        {
            Section = Category;
            Data.Menu.Add(FMenus::Section(Section));
        }
        Data.Menu.Add(FMenus::Action(Struct.DisplayName, EGraphEditorAction::Add, false, true, Entry->Name, Struct.Tooltip));
    }
    if (bLinked)
    {
        return;
    }
    Data.Menu.Add(FMenus::Section("Graph"));
    if (Data.Kind->GetComments != nullptr)
    {
        Data.Menu.Add(FMenus::Action("Comment", EGraphEditorAction::Comment, false, true, "", "A titled box behind the nodes. Moving it moves what lies in it"));
    }
    Data.Menu.Add(FMenus::Action("Paste", EGraphEditorAction::Paste, false, true, "", "Adds the parts that were copied"));
    AddExtensions(Data, Editor, "Canvas", MCommandArguments());
}

void FGraphEditor::AddExtensions(FGraphEditorData& Data, MEditor& Editor, FStringView Place, MCommandArguments Subject)
{
    const FStringView Kind = Data.Kind->Name.GetText();
    Subject.SetArgument("kind", Kind).SetArgument("graph", Data.Asset.ToString()).SetArgument("at", WritePlace(Data.Pending.Place));
    FMenus::AddExtensions(Data.Menu, Editor, FString::Format("Graph.{}", Place), Subject);
    const MAssetTypes& Types = Editor.GetApplication().GetRegistries().GetRegistry<MAssetTypes>();
    for (const FAssetTypeDesc* const Type : Types.GetSorted())
    {
        if (Types.IsA(Data.Kind->Name, Type->Name))
        {
            FMenus::AddExtensions(Data.Menu, Editor, FString::Format("Graph.{}.{}", Type->Name.GetText(), Place), Subject);
        }
    }
}

void FGraphEditor::OpenPartMenu(FGraphEditorData& Data, MEditor& Editor)
{
    Data.Menu.Clear();
    Data.bOpenMenu = true;
    Data.bSearchMenu = false;
    const FString& Id = Data.Pending.Id;
    const MGraph Graph = GetGraph(Data);
    const bool bChange = !Data.bReadOnly;
    const auto AddAction = [&Data](FStringView Label, EGraphEditorAction Action, FStringView Shortcut, bool bEnabled)
    {
        FMenuItem Item = FMenus::Action(Label, Action, false, bEnabled);
        Item.Shortcut = FString(Shortcut);
        Data.Menu.Add(MoveTemp(Item));
    };
    if (const int32 Link = Graph.FindLink(Id); Link != IndexNone)
    {
        AddAction("Straighten", EGraphEditorAction::Straighten, "", bChange && !Graph.GetLink(Link).Bends.IsEmpty());
        AddAction("Delete", EGraphEditorAction::Delete, "Del", bChange);
        const FGraphLink& Ends = Graph.GetLink(Link);
        AddExtensions(Data, Editor, "Link", MCommandArguments().SetArgument("link", Id).SetArgument("from", WritePin(Ends.From, Ends.Out)).SetArgument("to", WritePin(Ends.To, Ends.In)));
        return;
    }
    const FGraphNodeView* const Node = Data.Picture.Nodes.FindByPredicate([&Id](const FGraphNodeView& Each)
    {
        return Each.Id == Id;
    });
    if (Node != nullptr)
    {
        Data.Menu.Add(FMenus::Header(Node->Title));
    }
    if (Node != nullptr && Node->bOpens)
    {
        AddAction("Open", EGraphEditorAction::Open, "", true);
        if (Node->bGroup)
        {
            AddAction("Ungroup", EGraphEditorAction::Ungroup, "Ctrl Shift G", bChange);
        }
        Data.Menu.Add(FMenus::Separator());
    }
    AddAction("Cut", EGraphEditorAction::Cut, "Ctrl X", bChange);
    AddAction("Copy", EGraphEditorAction::Copy, "Ctrl C", true);
    AddAction("Duplicate", EGraphEditorAction::Duplicate, "Ctrl D", bChange);
    AddAction("Delete", EGraphEditorAction::Delete, "Del", bChange);
    Data.Menu.Add(FMenus::Separator());
    if (Data.Kind->GetComments != nullptr)
    {
        AddAction("Comment", EGraphEditorAction::Comment, "C", bChange && !GetChosen(Data, true).IsEmpty());
    }
    if (Data.Kind->GetGroups != nullptr)
    {
        AddAction("Group", EGraphEditorAction::Group, "Ctrl G", bChange);
    }
    MCommandArguments Subject = MCommandArguments().SetArgument(Node != nullptr ? "node" : "comment", Id);
    const FGraphEvent& Event = Data.Pending;
    if (!Event.From.IsEmpty() || !Event.To.IsEmpty())
    {
        Subject.SetArgument("pin", Event.From.IsEmpty() ? WritePin(Event.To, Event.In) : WritePin(Event.From, Event.Out));
    }
    AddExtensions(Data, Editor, "Node", MoveTemp(Subject));
}

TResult<FString> FGraphEditor::RunItem(FGraphEditorData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        const TResult<FString> Done = FMenus::Run(Editor, Item);
        Read(Data, Editor);
        return Done;
    }
    Run(Data, Editor, static_cast<EGraphEditorAction>(Item.Action), Item.Value);
    return FString();
}

void FGraphEditor::Run(FGraphEditorData& Data, MEditor& Editor, EGraphEditorAction Action, FStringView Value)
{
    const FString Chosen = GetChosen(Data);
    const MCommandArguments Parts = MCommandArguments().SetArgument("parts", Chosen);
    const bool bNeedsChosen = Action != EGraphEditorAction::Add && Action != EGraphEditorAction::Paste && Action != EGraphEditorAction::Comment
        && Action != EGraphEditorAction::Tidy && Action != EGraphEditorAction::ChooseAll && Action != EGraphEditorAction::ShowAll;
    const bool bChanges = Action != EGraphEditorAction::Copy && Action != EGraphEditorAction::Open && Action != EGraphEditorAction::ChooseAll
        && Action != EGraphEditorAction::ChooseNone && Action != EGraphEditorAction::ShowAll;
    if ((bNeedsChosen && Data.View.Chosen.IsEmpty()) || (bChanges && Data.bReadOnly))
    {
        return;
    }
    switch (Action)
    {
    case EGraphEditorAction::Add:
        Add(Data, Editor, Value);
        break;
    case EGraphEditorAction::Open:
        GoTo(Data, FString(Data.View.Chosen.Last()));
        break;
    case EGraphEditorAction::Copy:
        if (!Chosen.IsEmpty())
        {
            (void)Editor.RunCommand("graph.copy", MCommandArguments(Parts).SetArgument("graph", Data.Asset.ToString()));
        }
        break;
    case EGraphEditorAction::Cut:
        if (!Chosen.IsEmpty())
        {
            Run(Data, Editor, EGraphEditorAction::Copy);
            RunSteps(Data, Editor, "Cut Graph Parts", {FStep("graph.remove", Parts)});
        }
        break;
    case EGraphEditorAction::Paste:
        RunSteps(Data, Editor, "Paste Graph Parts", {FStep("graph.paste", MCommandArguments().SetArgument("at", WritePlace(Data.Pending.Place)).SetArgument("inside", Data.Level))});
        break;
    case EGraphEditorAction::Duplicate:
        if (!Chosen.IsEmpty())
        {
            // Beside the top left corner of what it copies
            TOptional<FVector2> Corner;
            const auto AddCorner = [&Data, &Corner](const FString& Id, FVector2 Place)
            {
                if (Data.View.Chosen.Contains(Id))
                {
                    Corner = Corner.IsSet() ? FVector2(FMath::Min(Corner->X, Place.X), FMath::Min(Corner->Y, Place.Y)) : Place;
                }
            };
            for (const FGraphNodeView& Node : Data.Picture.Nodes)
            {
                AddCorner(Node.Id, Node.Place - Node.Size * 0.5f);
            }
            for (const FGraphCommentView& Comment : Data.Picture.Comments)
            {
                AddCorner(Comment.Id, Comment.Place);
            }
            RunSteps(Data, Editor, "Duplicate Graph Parts", {FStep("graph.paste", MCommandArguments().SetArgument("text", GetGraph(Data).Copy(Chosen.Split(",")))
                .SetArgument("at", WritePlace((Corner.IsSet() ? *Corner : FVector2()) + CopyWay)).SetArgument("inside", Data.Level))});
        }
        break;
    case EGraphEditorAction::Delete:
        RunSteps(Data, Editor, "Remove Graph Parts", {FStep("graph.remove", MCommandArguments().SetArgument("parts", FString::Join(Data.View.Chosen, ",")))});
        break;
    case EGraphEditorAction::Comment:
    {
        MCommandArguments Arguments = MCommandArguments().SetArgument("text", "Comment");
        if (const FString Nodes = GetChosen(Data, true); !Nodes.IsEmpty())
        {
            Arguments.SetArgument("around", Nodes);
        }
        else
        {
            Arguments.SetArgument("at", WritePlace(Data.Pending.Place)).SetArgument("inside", Data.Level);
        }
        RunSteps(Data, Editor, "Add Comment", {FStep("graph.comment", MoveTemp(Arguments))});
        break;
    }
    case EGraphEditorAction::Group:
        if (!Chosen.IsEmpty())
        {
            RunSteps(Data, Editor, "Group Nodes", {FStep("graph.group", Parts)});
        }
        break;
    case EGraphEditorAction::Ungroup:
    {
        TArray<FStep> Steps;
        for (const FGraphNodeView& Node : Data.Picture.Nodes)
        {
            if (Node.bGroup && Data.View.Chosen.Contains(Node.Id))
            {
                Steps.Emplace("graph.ungroup", MCommandArguments().SetArgument("group", Node.Id));
            }
        }
        RunSteps(Data, Editor, "Ungroup Nodes", Steps);
        break;
    }
    case EGraphEditorAction::Straighten:
        RunSteps(Data, Editor, "Straighten Link", {FStep("graph.bend", MCommandArguments().SetArgument("link", Data.View.Chosen.Last()))});
        break;
    case EGraphEditorAction::Tidy:
        RunSteps(Data, Editor, "Tidy Graph", {FStep("graph.tidy", MCommandArguments().SetArgument("inside", Data.Level))});
        Data.View.bFit = true;
        break;
    case EGraphEditorAction::ChooseAll:
        Data.View.Chosen.Clear();
        for (const FGraphNodeView& Node : Data.Picture.Nodes)
        {
            Data.View.Chosen.Add(Node.Id);
        }
        for (const FGraphCommentView& Comment : Data.Picture.Comments)
        {
            Data.View.Chosen.Add(Comment.Id);
        }
        break;
    case EGraphEditorAction::ChooseNone:
        Data.View.Chosen.Clear();
        break;
    case EGraphEditorAction::ShowAll:
        Data.View.bFit = true;
        break;
    }
}

void FGraphEditor::RunSteps(FGraphEditorData& Data, MEditor& Editor, FStringView Title, const TArray<FStep>& Steps)
{
    const TArray<FString> Before = GetIds(GetGraph(Data));
    if (!Steps.IsEmpty())
    {
        const MScopedTransaction Transaction(Editor.GetTransactions(), Title, EChangeSource::Editor);
        for (const FStep& Step : Steps)
        {
            MCommandArguments Arguments = MCommandArguments(Step.Arguments);
            if (!Editor.RunCommand(Step.Command, Arguments.SetArgument("graph", Data.Asset.ToString())).IsSet())
            {
                break;
            }
        }
    }
    Read(Data, Editor);

    // New boxes are chosen, so that a person goes on with them. A new arrow is too, as it needs its rules
    TArray<FString> Added;
    for (const FGraphNodeView& Node : Data.Picture.Nodes)
    {
        if (!Before.Contains(Node.Id))
        {
            Added.Add(Node.Id);
        }
    }
    for (const FGraphCommentView& Comment : Data.Picture.Comments)
    {
        if (!Before.Contains(Comment.Id))
        {
            Added.Add(Comment.Id);
        }
    }
    for (const FGraphLinkView& Link : Data.Picture.Links)
    {
        if (Link.bArrow && Added.IsEmpty() && !Before.Contains(Link.Id))
        {
            Added.Add(Link.Id);
        }
    }
    Data.View.Chosen = Added.IsEmpty() ? Data.View.Chosen : Added;
}

void FGraphEditor::Add(FGraphEditorData& Data, MEditor& Editor, FStringView Type)
{
    // A new node lies with its first pin at the mouse when a link was dropped there
    const FGraphEvent Event = Data.Pending;
    const bool bLinked = Event.Type == EGraphEvent::AddLinked;
    const FVector2 Pin = FVector2(Event.From.IsEmpty() ? FGraphNodeView::PlainSize.X - FGraphLayout::PinInset : FGraphLayout::PinInset,
        FGraphLayout::TitleHeight + FGraphLayout::PinHeight * 0.5f);
    const FString Id = FPropertyIds::Make();
    TArray<FStep> Steps;
    Steps.Emplace("graph.add", MCommandArguments().SetArgument("type", Type).SetArgument("id", Id)
        .SetArgument("at", WritePlace(bLinked ? Event.Place - Pin : Event.Place)).SetArgument("inside", Data.Level));
    if (bLinked)
    {
        Steps.Emplace("graph.link", MCommandArguments().SetArgument("from", WritePin(Event.From.IsEmpty() ? Id : Event.From, Event.Out))
            .SetArgument("to", WritePin(Event.To.IsEmpty() ? Id : Event.To, Event.In)));
    }
    RunSteps(Data, Editor, "Add Node", Steps);
}

void FGraphEditor::MakePicture(FGraphEditorData& Data)
{
    if (Data.Kind == nullptr || Data.Values.Get() == nullptr)
    {
        return;
    }
    Data.Picture = FGraphLevels::MakePicture(GetGraph(Data), Data.Level, Data.Problems, Data.Unfolded);
}

void FGraphEditor::ShowGraph(FGraphEditorData& Data, MEditor& Editor)
{
    if (Data.Kind == nullptr || Data.Values.Get() == nullptr)
    {
        return;
    }
    const MGraph Graph = GetGraph(Data);
    Data.Problems = FGraphFiles::FindProblems(Editor.GetAuthoringContext(), Graph);
    MakePicture(Data);
    for (const FGraphEditorPane& Each : Data.Panes)
    {
        Each.Pane->Read(Graph);
    }
}

void FGraphEditor::DropOn(FGraphEditorData& Data, MEditor& Editor, const FGraphEvent& Event)
{
    const FGraphEditorPane* const Taker = Data.Panes.FindByPredicate([&Event](const FGraphEditorPane& Each) { return Each.Pane->GetDropType() == Event.From; });
    if (Taker == nullptr || Data.bReadOnly)
    {
        return;
    }
    const TResult<FString> Parts = Taker->Pane->Drop(GetGraph(Data), Event.Id, Data.Level);
    if (Parts.IsError())
    {
        SMenuList::Notify(Parts);
        return;
    }
    RunSteps(Data, Editor, "Add Node",
        {FStep("graph.paste", MCommandArguments().SetArgument("text", *Parts).SetArgument("at", WritePlace(Event.Place)).SetArgument("inside", Data.Level))});
}

TArray<FString> FGraphEditor::GetIds(const MGraph& Graph)
{
    TArray<FString> Ids;
    for (int32 Index = 0; Index < Graph.GetNodeCount(); ++Index)
    {
        Ids.Add(Graph.GetNode(Index).Id);
    }
    for (int32 Index = 0; Index < Graph.GetLinkCount(); ++Index)
    {
        Ids.Add(Graph.GetLink(Index).Id);
    }
    const auto AddParts = [&Ids](const auto* Parts)
    {
        for (int32 Index = 0; Parts != nullptr && Index < Parts->Num(); ++Index)
        {
            Ids.Add((*Parts)[Index].Id);
        }
    };
    AddParts(Graph.GetGroups());
    AddParts(Graph.GetComments());
    return Ids;
}

FString FGraphEditor::GetChosen(const FGraphEditorData& Data, bool bNodesOnly)
{
    const MGraph Graph = GetGraph(Data);
    TArray<FString> Ids;
    for (const FString& Id : Data.View.Chosen)
    {
        if (bNodesOnly ? Graph.FindNode(Id) != IndexNone : Graph.FindLink(Id) == IndexNone)
        {
            Ids.Add(Id);
        }
    }
    return FString::Join(Ids, ",");
}

MStructObject FGraphEditor::MakeCopy(const FGraphEditorData& Data)
{
    MStructObject Copy = MStructObject(*Data.Kind->Struct);
    FReflection::CopyShared(*Data.Kind->Struct, Copy.Get(), *Data.Kind->Struct, Data.Values.Get());
    return Copy;
}
