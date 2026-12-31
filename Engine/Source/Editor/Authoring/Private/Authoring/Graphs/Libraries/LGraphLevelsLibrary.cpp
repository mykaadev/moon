#include "Authoring/Graphs/Libraries/LGraphLevelsLibrary.h"

#include "Authoring/Graphs/Libraries/LGraphLayoutLibrary.h"
#include "Core/Reflection/Types/FReflectionInfo.h"

// A type of pin and its color
struct FGraphTypeHue final
{
    /** InType has InHue */
    constexpr FGraphTypeHue(FName InType, EUIHue InHue)
        : Type(InType), Hue(InHue)
    {
    }

    /** The type */
    FName Type;

    /** Its color */
    EUIHue Hue = EUIHue::Gray;
};

/** The colors of the types that every kind of graph can have. No other type is gold, so that people see at once what runs */
static constexpr FGraphTypeHue KnownHues[] = {
    FGraphTypeHue("Execute", EUIHue::Gold), FGraphTypeHue("Bool", EUIHue::Orange), FGraphTypeHue("Int", EUIHue::Cyan),
    FGraphTypeHue("Float", EUIHue::Green), FGraphTypeHue("Text", EUIHue::Pink), FGraphTypeHue("Vector2", EUIHue::Mint),
    FGraphTypeHue("Vector", EUIHue::Sand), FGraphTypeHue("Rotation", EUIHue::Violet), FGraphTypeHue("Color", EUIHue::Blue),
    FGraphTypeHue("Numbers", EUIHue::Steel), FGraphTypeHue("Normal", EUIHue::Violet),
};

/** The colors of all other types */
static constexpr EUIHue TypeHues[] = {EUIHue::Blue, EUIHue::Orange, EUIHue::Teal, EUIHue::Pink, EUIHue::Green, EUIHue::Violet, EUIHue::Cyan, EUIHue::Steel};

FGraphPicture LGraphLevelsLibrary::MakePicture(const MGraph& Graph, FStringView Level, const TArray<FGraphProblem>& Found, TArrayView<const FString> Open)
{
    FGraphPicture Picture;
    TMap<FString, int32> Boxes;
    const TMap<FString, bool> Used = GetEnds(Graph);
    TMap<FString, FString> Problems;
    for (const FGraphProblem& Problem : Found)
    {
        FString& Text = Problems.FindOrAdd(Problem.Part);
        Text = Text.IsEmpty() ? Problem.Message : FString::Format("{}\n{}", Text, Problem.Message);
    }
    TArray<FVector2> Corners;
    TArray<FGraphNodeDesc> Descs;
    for (int32 Index = 0; Index < Graph.GetNodeCount(); ++Index)
    {
        const FGraphNode& Node = Graph.GetNode(Index);
        if (Node.Inside != Level)
        {
            continue;
        }
        FGraphNodeDesc Desc = Graph.Describe(Index);
        FGraphNodeView& View = Picture.Nodes.Emplace();
        const auto IsRare = [&Used, &Node](const FGraphPin& Pin) { return Pin.Show == EGraphShow::WhenOpen && Used.Find(GetEnd(Node.Id, Pin.Name, Pin.bInput)) == nullptr; };
        View.bUnfolds = !Desc.bOpens && Desc.Pins.ContainsByPredicate(IsRare);
        const bool bOpen = Open.Contains(Node.Id);
        View.bUnfolded = bOpen;
        if (!bOpen)
        {
            (void)Desc.Pins.RemoveAll(IsRare);
        }
        View.Id = Node.Id;
        View.Title = Desc.Title;
        View.Subject = Desc.Subject;
        View.Icon = Desc.Icon;
        View.Hue = Desc.Hue;
        View.Note = Node.Note;
        View.bArrows = !Desc.HasPins();
        View.bOpens = Desc.bOpens;
        View.Lines = Desc.Summary.IsEmpty() ? TArray<FString>() : Desc.Summary.Split("\n");
        const FString* const Problem = Problems.Find(Node.Id);
        View.bBroken = Problem != nullptr;
        View.Problem = Problem != nullptr ? GetShortProblem(*Problem, Desc.Title) : FString();
        const FStructInfo* const Struct = Graph.GetValue(Index).GetStruct();
        const FString About = Struct != nullptr && !Struct->Tooltip.IsEmpty() ? FString::Format("{}\n{}", Struct->DisplayName, Struct->Tooltip) : Desc.Title;
        View.Tooltip = Problem != nullptr ? FString::Format("{}\n{}", About, *Problem) : About;
        if (Desc.bOpens)
        {
            View.Tooltip += "\nDouble-click it to see what is in it.";
        }
        if (View.bUnfolds)
        {
            View.Tooltip += bOpen ? "\nDouble-click it to show only what matters most." : "\nDouble-click it to show all of its values.";
        }
        for (int32 Pin = 0; Pin < Desc.Pins.Num(); ++Pin)
        {
            AddPin(View, Desc, Pin, Node.Id);
        }
        Boxes.Add(Node.Id, Picture.Nodes.Num() - 1);
        Corners.Add(Node.Place);
        Descs.Add(Desc);
    }
    for (int32 Index = 0; Graph.GetGroups() != nullptr && Index < Graph.GetGroups()->Num(); ++Index)
    {
        const FGraphGroup& Group = (*Graph.GetGroups())[Index];
        if (Group.Inside != Level)
        {
            continue;
        }
        FGraphNodeView& View = Picture.Nodes.Emplace();
        View.Id = Group.Id;
        View.Title = Group.Text;
        View.Icon = EUIIcon::Layers;
        View.bGroup = true;
        View.bOpens = true;
        View.Tooltip = FString::Format("{}\nA group. Double-click it to see what is in it.", Group.Text);
        Boxes.Add(Group.Id, Picture.Nodes.Num() - 1);
        Corners.Add(Group.Place);
        Descs.Emplace().Title = Group.Text;
    }
    for (int32 Index = 0; Graph.GetComments() != nullptr && Index < Graph.GetComments()->Num(); ++Index)
    {
        const FGraphComment& Comment = (*Graph.GetComments())[Index];
        if (Comment.Inside == Level)
        {
            FGraphCommentView& View = Picture.Comments.Emplace();
            View.Id = Comment.Id;
            View.Text = Comment.Text;
            View.Hue = Comment.Hue;
            View.Place = Comment.Place;
            View.Size = Comment.Size;
        }
    }

    // A group has a pin for each pin in it that a link from outside uses
    const TMap<FString, FString> Holders = GetHolders(Graph);
    struct FEnds final
    {
        /** The link */
        const FGraphLink* Link = nullptr;

        /** Its place in the graph */
        int32 Place = 0;

        /** The boxes at its ends, or IndexNone for one on another level */
        int32 From = IndexNone;
        int32 To = IndexNone;
    };
    TArray<FEnds> Shown;
    const auto FindEnd = [&Holders, &Boxes, Level](FStringView Id)
    {
        const int32* const Box = Boxes.Find(FindBox(Holders, Id, Level));
        return Box != nullptr ? *Box : IndexNone;
    };
    const auto MarkPin = [&Picture, &Graph, &Descs](int32 Box, FStringView Id, FStringView Name, bool bInput)
    {
        const int32 Node = Graph.FindNode(Id);
        if (Box == IndexNone || Node == IndexNone)
        {
            return;
        }
        FGraphNodeView& View = Picture.Nodes[Box];
        if (View.bGroup && FindPin(View, Id, Name, bInput) == IndexNone)
        {
            const FGraphNodeDesc Desc = Graph.Describe(Node);
            if (const FGraphPin* const Pin = Desc.FindPin(Name, bInput))
            {
                // A group says of which node the pin is, and also which pin when the node has more. The value is set in that node
                const bool bNamed = LGraphLayoutLibrary::HasLabel(Desc, static_cast<int32>(Pin - &Desc.Pins[0]));
                FGraphPin& Added = Descs[Box].Pins.Emplace(*Pin);
                Added.Label = bNamed ? FString::Format("{} \xC2\xB7 {}", Desc.Title, Pin->Label.IsEmpty() ? Pin->Name : Pin->Label) : Desc.Title;
                Added.Property = nullptr;
                AddPin(View, Descs[Box], Descs[Box].Pins.Num() - 1, Id);
            }
        }
        if (const int32 Pin = FindPin(View, Id, Name, bInput); Pin != IndexNone)
        {
            View.Pins[Pin].bLinked = true;
        }
    };
    for (int32 Index = 0; Index < Graph.GetLinkCount(); ++Index)
    {
        const FGraphLink& Link = Graph.GetLink(Index);
        FEnds Ends;
        Ends.Link = &Link;
        Ends.Place = Index;
        Ends.From = FindEnd(Link.From);
        Ends.To = FindEnd(Link.To);
        const bool bInBox = Ends.From == Ends.To && Ends.From != IndexNone && Picture.Nodes[Ends.From].Id != Link.From;
        if (bInBox)
        {
            continue;
        }
        MarkPin(Ends.From, Link.From, Link.Out, false);
        MarkPin(Ends.To, Link.To, Link.In, true);
        if (Ends.From != IndexNone && Ends.To != IndexNone)
        {
            Shown.Add(Ends);
        }
    }
    for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
    {
        Place(Picture.Nodes[Index], Descs[Index], Corners[Index]);
    }
    for (const FEnds& Ends : Shown)
    {
        FGraphLinkView& View = Picture.Links.Emplace(Ends.From, Ends.To);
        View.Id = Ends.Link->Id;
        View.Out = FindPin(Picture.Nodes[Ends.From], Ends.Link->From, Ends.Link->Out, false);
        View.In = FindPin(Picture.Nodes[Ends.To], Ends.Link->To, Ends.Link->In, true);
        View.Bends = Ends.Link->Bends;
        const FString* const Problem = Problems.Find(View.Id);
        View.bBroken = Problem != nullptr;
        View.Problem = Problem != nullptr ? *Problem : FString();
        View.bArrow = Picture.Nodes[Ends.From].bArrows && Picture.Nodes[Ends.To].bArrows;
        View.Label = View.bArrow ? Graph.DescribeLink(Ends.Place).Label : FString();
    }
    return Picture;
}

FString LGraphLevelsLibrary::GetLevel(const MGraph& Graph, FStringView Id)
{
    const int32 Link = Graph.FindLink(Id);
    const TMap<FString, FString> Holders = GetHolders(Graph);
    const FString* const Holder = Holders.Find(Link != IndexNone ? Graph.GetLink(Link).From : FString(Id));
    return Holder != nullptr ? *Holder : FString();
}

TArray<FString> LGraphLevelsLibrary::GetPath(const MGraph& Graph, FStringView Level)
{
    const TMap<FString, FString> Holders = GetHolders(Graph);
    TArray<FString> Path;
    for (FString Id = FString(Level); !Id.IsEmpty() && !Path.Contains(Id);)
    {
        Path.Insert(Id, 0);
        const FString* const Holder = Holders.Find(Id);
        Id = Holder != nullptr ? *Holder : FString();
    }
    return Path;
}

FString LGraphLevelsLibrary::GetName(const MGraph& Graph, FStringView Id)
{
    if (const int32 Node = Graph.FindNode(Id); Node != IndexNone)
    {
        return Graph.Describe(Node).Title;
    }
    const FGraphGroup* const Group = Graph.GetGroups() == nullptr ? nullptr : Graph.GetGroups()->FindByPredicate([Id](const FGraphGroup& Each)
    {
        return Each.Id == Id;
    });
    return Group != nullptr ? Group->Text : FString();
}

EUIHue LGraphLevelsLibrary::GetTypeHue(FName Type)
{
    for (const FGraphTypeHue& Known : KnownHues)
    {
        if (Known.Type == Type)
        {
            return Known.Hue;
        }
    }
    return Type.IsEmpty() ? EUIHue::Gray : TypeHues[Type.GetTypeHash() % GetArrayCount(TypeHues)];
}

FString LGraphLevelsLibrary::FindBox(const TMap<FString, FString>& Holders, FStringView Id, FStringView Level)
{
    // A file that a person changed can hold parts that lie in each other, so the way up ends
    FString Box = FString(Id);
    for (int32 Step = 0; Step <= Holders.Num(); ++Step)
    {
        const FString* const Holder = Holders.Find(Box);
        if (Holder == nullptr || *Holder == Level)
        {
            return Holder != nullptr ? Box : FString();
        }
        Box = *Holder;
    }
    return FString();
}

TMap<FString, FString> LGraphLevelsLibrary::GetHolders(const MGraph& Graph)
{
    TMap<FString, FString> Holders;
    for (int32 Index = 0; Index < Graph.GetNodeCount(); ++Index)
    {
        Holders.Add(Graph.GetNode(Index).Id, Graph.GetNode(Index).Inside);
    }
    const auto AddParts = [&Holders](const auto* Parts)
    {
        for (int32 Index = 0; Parts != nullptr && Index < Parts->Num(); ++Index)
        {
            Holders.Add((*Parts)[Index].Id, (*Parts)[Index].Inside);
        }
    };
    AddParts(Graph.GetComments());
    AddParts(Graph.GetGroups());
    return Holders;
}

TMap<FString, bool> LGraphLevelsLibrary::GetEnds(const MGraph& Graph)
{
    TMap<FString, bool> Ends;
    for (int32 Index = 0; Index < Graph.GetLinkCount(); ++Index)
    {
        const FGraphLink& Link = Graph.GetLink(Index);
        Ends.Add(GetEnd(Link.From, Link.Out, false), true);
        Ends.Add(GetEnd(Link.To, Link.In, true), true);
    }
    return Ends;
}

FString LGraphLevelsLibrary::GetShortProblem(FStringView Message, FStringView Title)
{
    // The first one is enough, as the tooltip and the list of problems have all
    const int32 End = Message.Find("\n");
    FStringView First = End != IndexNone ? Message.Left(End) : Message;
    if (First.StartsWith(Title) && First.Len() > Title.Len() + 1)
    {
        First = First.Mid(Title.Len() + 1);
    }
    return FString::Format("{}{}", FString(First.Left(1)).ToUpper(), First.Mid(1));
}

void LGraphLevelsLibrary::AddPin(FGraphNodeView& View, const FGraphNodeDesc& Desc, int32 Index, FStringView Id)
{
    const FGraphPin& Pin = Desc.Pins[Index];
    FGraphPinView& Added = View.Pins.Emplace();
    Added.Node = FString(Id);
    Added.Name = Pin.Name;
    Added.Type = FString(Pin.Type.GetText());
    Added.Hue = Pin.Hue.IsSet() ? *Pin.Hue : GetTypeHue(Pin.Type);
    Added.bInput = Pin.bInput;
    Added.bMany = Pin.bMany;
    Added.bRuns = Pin.bRuns;
    Added.bLinks = Pin.bLinks;
    if (Pin.Property != nullptr)
    {
        Added.Field = Pin.Within + Pin.Property->Name;
        Added.Hint = Pin.Hint;
        Added.bFills = Pin.Property->Type == EPropertyType::String || Pin.Property->Type == EPropertyType::AssetId;
        Added.FieldWidth = LGraphLayoutLibrary::GetFieldWidth(*Pin.Property, Pin.Text);
    }
    if (Pin.BeforeProperty != nullptr)
    {
        Added.Before = Pin.Within + Pin.BeforeProperty->Name;
        Added.BeforeWidth = LGraphLayoutLibrary::GetFieldWidth(*Pin.BeforeProperty, {});
    }
}

void LGraphLevelsLibrary::Place(FGraphNodeView& View, const FGraphNodeDesc& Desc, FVector2 Corner)
{
    const FGraphNodeLayout Layout = LGraphLayoutLibrary::Place(Desc);
    for (int32 Index = 0; Index < View.Pins.Num(); ++Index)
    {
        // Which names show depends on the other pins too
        const FGraphPin& Pin = Desc.Pins[Index];
        View.Pins[Index].Offset = Layout.Pins[Index];
        View.Pins[Index].FieldEnd = Layout.FieldEnds[Index];
        View.Pins[Index].Label = !LGraphLayoutLibrary::HasLabel(Desc, Index) ? FString() : FString(LGraphLayoutLibrary::GetLabel(Pin));
    }
    View.LinesPlace = Layout.Lines;
    View.PicturePlace = Desc.bPicture ? TOptional<FVector2>(Layout.Picture) : TOptional<FVector2>();
    View.LinesEnd = Layout.LinesEnd;
    View.Size = Layout.Size;
    View.Place = Corner + View.Size * 0.5f;
}

int32 LGraphLevelsLibrary::FindPin(const FGraphNodeView& View, FStringView Id, FStringView Name, bool bInput)
{
    return View.Pins.IndexOfByPredicate([Id, Name, bInput](const FGraphPinView& Pin)
    {
        return Pin.bLinks && Pin.bInput == bInput && Pin.Node == Id && Pin.Name == Name;
    });
}
