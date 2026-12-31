#include "Authoring/Graphs/Objects/MGraph.h"

#include "Authoring/Graphs/Types/GraphsTypes.h"
#include "Core/Reflection/Libraries/LKindChoicesLibrary.h"
#include "Core/Reflection/Libraries/LPropertyIdsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Objects/MStructObject.h"
#include "World/Registries/MComponentRegistry.h"

FGraphNodeDesc MGraph::Describe(int32 Index) const
{
    void* const Element = GetElement(*Kind.Nodes, Index);
    const FAnyValue& Any = Kind.GetValue(Element);
    FGraphNodeDesc Desc;
    const FGraphValue* const Value = Kind.FindValue(Element);
    if (Value == nullptr)
    {
        Desc.Title = "Missing";
        Desc.Icon = EUIIcon::TriangleAlert;
        Desc.Summary = Any.GetKeptText();
        Desc.Problems.Add(Any.GetProblem().IsEmpty() ? FString("holds nothing") : Any.GetProblem());
        return Desc;
    }
    const FAnyValue& Shown = Any.GetShown();
    Desc.Title = Shown.GetStruct()->DisplayName;
    Value->Describe(Desc);
    for (FGraphPin& Pin : Desc.Pins)
    {
        // The properties of what the node holds count as its own
        const bool bWithin = &Shown != &Any && FindInputProperty(*Any.GetStruct(), Pin.Name) == nullptr;
        const FAnyValue& Owner = bWithin ? Shown : Any;
        const FStructInfo& Struct = *Owner.GetStruct();
        Pin.Within = bWithin ? FString::Format("{}.", Any.GetStruct()->Shows) : FString();
        Pin.Property = Pin.bInput && !Pin.bRuns ? FindInputProperty(Struct, Pin.Name) : nullptr;
        // A property with a name for people shows it, as the panel on the right does
        if (Pin.Property != nullptr && Pin.bLinks && Pin.Label.IsEmpty() && Pin.Property->DisplayName != Pin.Name)
        {
            Pin.Label = Pin.Property->DisplayName;
        }
        Pin.Hint = Pin.Property != nullptr ? Pin.Property->DisplayName : FString();
        Pin.BeforeProperty = Pin.Before.IsEmpty() ? nullptr : FindInputProperty(Struct, Pin.Before);
        Pin.Text = Pin.Property != nullptr && Pin.Property->Type == EPropertyType::String ? Pin.Property->GetValue<FString>(Owner.GetAddress()) : FString();
        if (Pin.Show == EGraphShow::WhenSet && Pin.Property != nullptr)
        {
            Pin.Show = LReflectionLibrary::IsDefault(Struct, *Pin.Property, Owner.GetAddress()) ? EGraphShow::WhenOpen : EGraphShow::Always;
        }
        Pin.Type = Pin.Type.IsEmpty() && Pin.Property != nullptr ? GetPinType(*Pin.Property) : Pin.Type;
    }
    if (!Any.GetProblem().IsEmpty())
    {
        Desc.Problems.Add(Any.GetProblem());
    }
    return Desc;
}

const FPropertyInfo* MGraph::FindInputProperty(const FStructInfo& Struct, FStringView Name)
{
    const FPropertyInfo* const Property = Struct.Properties.FindByPredicate([Name](const FPropertyInfo& Each)
    {
        // The name of a bool starts with a b that people do not read
        return Each.Name == Name || (Each.Type == EPropertyType::Bool && Each.Name.StartsWith("b") && Each.Name.Mid(1) == Name);
    });
    return Property != nullptr && Property->bEditable && !GetPinType(*Property).IsEmpty() ? Property : nullptr;
}

FName MGraph::GetPinType(const FPropertyInfo& Property)
{
    switch (Property.Type)
    {
    case EPropertyType::Bool:     return "Bool";
    case EPropertyType::Int32:    return "Int";
    case EPropertyType::Float:    return "Float";
    case EPropertyType::String:   return "Text";
    case EPropertyType::Name:     return "Name";
    case EPropertyType::Vector2:  return "Vector2";
    case EPropertyType::Vector:   return "Vector";
    case EPropertyType::Rotation: return "Rotation";
    case EPropertyType::Color:    return "Color";
    case EPropertyType::AssetId:  return Property.AssetType.IsEmpty() ? FName("Asset") : FName::FromRuntime(Property.AssetType);
    case EPropertyType::Enum:     return FName::FromRuntime(Property.Enum->Name);
    case EPropertyType::EntityRef:
    case EPropertyType::Curve:
    case EPropertyType::Struct:
    case EPropertyType::List:
    case EPropertyType::AnyOf:
        break;
    }
    return FName();
}

int32 MGraph::FindNode(FStringView Id) const
{
    for (int32 Index = 0; Index < GetNodeCount(); ++Index)
    {
        if (GetNode(Index).Id == Id)
        {
            return Index;
        }
    }
    return IndexNone;
}

FGraphLinkDesc MGraph::DescribeLink(int32 Index) const
{
    FGraphLinkDesc Desc;
    if (Kind.DescribeLink != nullptr)
    {
        Kind.DescribeLink(GetElement(*Kind.Links, Index), Desc);
    }
    return Desc;
}

int32 MGraph::FindLink(FStringView Id) const
{
    for (int32 Index = 0; Index < GetLinkCount(); ++Index)
    {
        if (GetLink(Index).Id == Id)
        {
            return Index;
        }
    }
    return IndexNone;
}

TResult<FGraphPart> MGraph::FindPart(FStringView Id) const
{
    FGraphPart Part;
    if (const int32 Node = FindNode(Id); Node != IndexNone)
    {
        FAnyValue& Value = GetValue(Node);
        Part.Struct = Value.GetStruct();
        Part.Object = Value.GetAddress();
        return Part.Object != nullptr ? TResult<FGraphPart>(Part) : MakeError("No module has the type of the node '{}'.", Id);
    }
    if (const int32 Link = FindLink(Id); Link != IndexNone)
    {
        Part.Struct = Kind.Links->List->Element.Struct;
        Part.Object = GetElement(*Kind.Links, Link);
        return Part;
    }
    const auto FindIn = [&Part, Id]<typename PartType>(TArray<PartType>* Parts)
    {
        for (int32 Index = 0; Parts != nullptr && Index < Parts->Num(); ++Index)
        {
            if ((*Parts)[Index].Id == Id)
            {
                Part.Struct = &LReflectionLibrary::GetStruct<PartType>();
                Part.Object = &(*Parts)[Index];
            }
        }
    };
    FindIn(GetComments());
    FindIn(GetGroups());
    return Part.Object != nullptr ? TResult<FGraphPart>(Part) : MakeError("The graph has no part '{}'.", Id);
}

TResult<FKindChoice> MGraph::FindType(FStringView Type) const
{
    const TOptional<FKindChoice> Choice = LKindChoicesLibrary::Find(*Kind.Values, Type);
    if (!Choice.IsSet())
    {
        TArray<FString> Names;
        for (const FKindChoice& Each : LKindChoicesLibrary::Gather(*Kind.Values))
        {
            Names.Add(Each.GetName());
        }
        return MakeError("The kind {} has no nodes of the type '{}'. It has {}.", Kind.Struct->DisplayName, Type, FString::Join(Names, ", "));
    }
    return *Choice;
}

TResult<FGraphNodeDesc> MGraph::DescribeType(FStringView Type) const
{
    const TResult<FKindChoice> Choice = FindType(Type);
    ENGINE_RETURN_IF_ERROR(Choice);

    // A graph with only that node says what it shows
    MStructObject Values = MStructObject(*Kind.Struct);
    const MGraph Alone = MGraph(Kind, Values.Get());
    Choice->PutIn(Kind.GetValue(Alone.AddElement(*Kind.Nodes)));
    return Alone.Describe(0);
}

TResult<void> MGraph::CheckHolder(int32 Index, FStringView Inside) const
{
    if (Kind.CanAdd == nullptr)
    {
        return {};
    }

    // A group is only a look: what lies in it lies where the group does
    FString Holder = FString(Inside);
    const TArray<FGraphGroup>* const Groups = GetGroups();
    for (int32 Steps = 0; Groups != nullptr && Steps < Groups->Num(); ++Steps)
    {
        const FGraphGroup* const Group = Groups->FindByPredicate([&Holder](const FGraphGroup& Each) { return Each.Id == Holder; });
        Holder = Group != nullptr ? Group->Inside : Holder;
    }
    const int32 Place = Holder.IsEmpty() ? IndexNone : FindNode(Holder);
    const void* const Element = Place != IndexNone ? GetElement(*Kind.Nodes, Place) : nullptr;
    return Kind.CanAdd(GetElement(*Kind.Nodes, Index), Element != nullptr && Kind.FindValue(Element) != nullptr ? Element : nullptr);
}

TResult<FString> MGraph::AddNode(FStringView Type, FVector2 Place, FStringView Inside) const
{
    const TResult<FKindChoice> Choice = FindType(Type);
    ENGINE_RETURN_IF_ERROR(Choice);
    if (!Inside.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(CheckParts({FString(Inside)}));
    }
    const FString Id = MakeId();
    void* const Element = AddElement(*Kind.Nodes);
    FGraphNode& Node = Kind.GetNode(Element);
    Node.Id = Id;
    Node.Place = Place;
    Node.Inside = FString(Inside);
    Choice->PutIn(Kind.GetValue(Element));
    const int32 Index = GetNodeCount() - 1;
    if (const TResult<void> Fits = CheckHolder(Index, Inside); Fits.IsError())
    {
        RemoveElements(*Kind.Nodes, [Index](int32 Each) { return Each == Index; });
        return Fits.GetError();
    }
    FGraphStart Start;
    Kind.FindValue(Element)->Begin(Start);
    TArray<FString> Ids;
    for (const FGraphStart::FNode& Each : Start.Nodes)
    {
        const FKindEntry* const Inner = Kind.Values->GetEntries().FindByPredicate([&Each](const FKindEntry& Known) { return Known.Type->Struct == Each.Type; });
        const TResult<FString> Added = Inner != nullptr ? AddNode(Inner->Name, Each.Place, Id) : MakeError("No module has the type of a node that lies in a new one.");
        ENGINE_RETURN_IF_ERROR(Added);
        Ids.Add(*Added);
    }
    for (const FGraphStart::FLink& Each : Start.Links)
    {
        ENGINE_RETURN_IF_ERROR(AddLink(Ids[Each.From], Each.Out, Ids[Each.To], Each.In));
    }
    return Id;
}

TResult<void> MGraph::SetId(FStringView Id, FStringView NewId) const
{
    if (NewId.TrimStartAndEnd() != NewId || NewId.IsEmpty() || NewId.Contains(".") || NewId.Contains(","))
    {
        return MakeError("'{}' cannot be an id: it has no spaces at its ends, no dots and no commas.", NewId);
    }
    if (HasPart(NewId))
    {
        return MakeError("The graph has a part '{}' already.", NewId);
    }
    const auto Replace = [Old = FString(Id), NewId](FString& Text)
    {
        if (Text == Old)
        {
            Text = FString(NewId);
        }
    };
    VisitParts([&Replace](FString& Each, FVector2, FString& Inside)
    {
        Replace(Each);
        Replace(Inside);
    });
    for (int32 Index = 0; Index < GetLinkCount(); ++Index)
    {
        FGraphLink& Link = GetLink(Index);
        Replace(Link.Id);
        Replace(Link.From);
        Replace(Link.To);
    }
    return {};
}

TResult<void> MGraph::CheckLink(FStringView From, FStringView Out, FStringView To, FStringView In) const
{
    const int32 Start = FindNode(From);
    const int32 End = FindNode(To);
    if (Start == IndexNone || End == IndexNone)
    {
        return MakeError("The graph has no node '{}'.", Start == IndexNone ? From : To);
    }
    const FGraphNodeDesc StartDesc = Describe(Start);
    const FGraphNodeDesc EndDesc = Describe(End);
    if (GetNode(Start).Inside != GetNode(End).Inside && !StartDesc.HasPins())
    {
        return MakeError("{} and {} do not lie in the same place.", StartDesc.Title, EndDesc.Title);
    }
    if (StartDesc.HasPins() != EndDesc.HasPins())
    {
        return MakeError("{} has no pins to link.", !StartDesc.HasPins() ? StartDesc.Title : EndDesc.Title);
    }
    if (StartDesc.HasPins())
    {
        const FGraphPin* const OutPin = StartDesc.FindPin(Out, false);
        const FGraphPin* const InPin = EndDesc.FindPin(In, true);
        if (OutPin == nullptr || InPin == nullptr)
        {
            return OutPin == nullptr ? MakeError("{} has no output '{}'.", StartDesc.Title, Out) : MakeError("{} has no input '{}'.", EndDesc.Title, In);
        }
        if (Start == End)
        {
            return MakeError("{} cannot link to itself.", StartDesc.Title);
        }
        if (Kind.CanJoin != nullptr ? !Kind.CanJoin(OutPin->Type, InPin->Type) : OutPin->Type != InPin->Type)
        {
            return MakeError("{} gives {}, and {} takes {}.", Out, OutPin->Type.GetText(), In, InPin->Type.GetText());
        }
        for (int32 Index = 0; Index < GetLinkCount(); ++Index)
        {
            const FGraphLink& Link = GetLink(Index);
            if (Link.From == From && Link.Out == Out && Link.To == To && Link.In == In)
            {
                return MakeError("They are linked already.");
            }
        }
    }
    void* const StartNode = GetElement(*Kind.Nodes, Start);
    void* const EndNode = GetElement(*Kind.Nodes, End);
    if (Kind.CanLink != nullptr && Kind.FindValue(StartNode) != nullptr && Kind.FindValue(EndNode) != nullptr)
    {
        return Kind.CanLink(StartNode, EndNode);
    }
    return {};
}

TResult<FString> MGraph::AddLink(FStringView From, FStringView Out, FStringView To, FStringView In) const
{
    ENGINE_RETURN_IF_ERROR(CheckLink(From, Out, To, In));
    const FGraphNodeDesc StartDesc = Describe(FindNode(From));
    const FGraphNodeDesc EndDesc = Describe(FindNode(To));
    const FGraphPin* const OutPin = StartDesc.FindPin(Out, false);
    const FGraphPin* const InPin = EndDesc.FindPin(In, true);
    RemoveElements(*Kind.Links, [this, OutPin, InPin, From, Out, To, In](int32 Index)
    {
        const FGraphLink& Link = GetLink(Index);
        return (OutPin != nullptr && !OutPin->bMany && Link.From == From && Link.Out == Out)
            || (InPin != nullptr && !InPin->bMany && Link.To == To && Link.In == In);
    });
    const FString Id = MakeId();
    FGraphLink& Link = Kind.GetLink(AddElement(*Kind.Links));
    Link.Id = Id;
    Link.From = FString(From);
    Link.Out = FString(Out);
    Link.To = FString(To);
    Link.In = FString(In);
    return Id;
}

TResult<FString> MGraph::AddLinkAnywhere(FStringView From, FStringView Out, FStringView To, FStringView In) const
{
    const int32 Start = FindNode(From);
    const int32 End = FindNode(To);
    if (Start == IndexNone || End == IndexNone)
    {
        return AddLink(From, Out, To, In);
    }
    const FGraphNodeDesc StartDesc = Describe(Start);
    const FGraphNodeDesc EndDesc = Describe(End);
    const auto IsFree = [this](const FGraphPin& Pin, FStringView Node)
    {
        for (int32 Index = 0; !Pin.bMany && Index < GetLinkCount(); ++Index)
        {
            const FGraphLink& Link = GetLink(Index);
            if (Pin.bInput ? Link.To == Node && Link.In == Pin.Name : Link.From == Node && Link.Out == Pin.Name)
            {
                return false;
            }
        }
        return true;
    };

    // Pins that lose no other link come first
    for (const bool bOnlyFree : {true, false})
    {
        for (const FGraphPin& OutPin : StartDesc.Pins)
        {
            for (const FGraphPin& InPin : EndDesc.Pins)
            {
                const bool bWanted = !OutPin.bInput && InPin.bInput && InPin.bLinks && (Out.IsEmpty() || OutPin.Name == Out) && (In.IsEmpty() || InPin.Name == In);
                const bool bFits = bWanted && (!bOnlyFree || (IsFree(OutPin, From) && IsFree(InPin, To)));
                if (bFits && CheckLink(From, OutPin.Name, To, InPin.Name).IsOk())
                {
                    return AddLink(From, OutPin.Name, To, InPin.Name);
                }
            }
        }
    }

    // The first pins of each side say what is wrong
    const auto GetFirst = [](const FGraphNodeDesc& Desc, bool bInput)
    {
        const FGraphPin* const First = Desc.Pins.FindByPredicate([bInput](const FGraphPin& Pin)
        {
            return Pin.bLinks && Pin.bInput == bInput;
        });
        return First != nullptr ? FString(First->Name) : FString();
    };
    return AddLink(From, Out.IsEmpty() ? GetFirst(StartDesc, false) : FString(Out), To, In.IsEmpty() ? GetFirst(EndDesc, true) : FString(In));
}

TResult<FString> MGraph::AddComment(FStringView Text, FVector2 Place, FVector2 Size, FStringView Inside) const
{
    if (GetComments() == nullptr)
    {
        return MakeError("The kind {} has no comments.", Kind.Struct->DisplayName);
    }
    const FString Id = MakeId();
    FGraphComment& Comment = GetComments()->Emplace();
    Comment.Id = Id;
    Comment.Text = FString(Text);
    Comment.Place = Place;
    Comment.Size = Size;
    Comment.Inside = FString(Inside);
    return Id;
}

TResult<FString> MGraph::AddGroup(FStringView Text, const TArray<FString>& Ids) const
{
    if (GetGroups() == nullptr)
    {
        return MakeError("The kind {} has no groups.", Kind.Struct->DisplayName);
    }
    ENGINE_RETURN_IF_ERROR(CheckParts(Ids));
    FGraphGroup Group;
    TOptional<FString> Holder;
    bool bApart = false;
    VisitParts([&Ids, &Group, &Holder, &bApart](const FString& Id, FVector2 Place, const FString& Inside)
    {
        if (Ids.Contains(Id))
        {
            bApart = bApart || (Holder.IsSet() && *Holder != Inside);
            Group.Place = Holder.IsSet() ? FVector2(LMathLibrary::Min(Group.Place.X, Place.X), LMathLibrary::Min(Group.Place.Y, Place.Y)) : Place;
            Holder = Inside;
        }
    });
    if (!Holder.IsSet() || bApart)
    {
        return Holder.IsSet() ? MakeError("They do not lie in the same place.") : MakeError("A group holds nodes, comments and groups.");
    }
    Group.Id = MakeId();
    Group.Text = FString(Text);
    Group.Inside = *Holder;
    VisitParts([&Ids, &Group](const FString& Id, FVector2, FString& Inside)
    {
        if (Ids.Contains(Id))
        {
            Inside = Group.Id;
        }
    });
    return GetGroups()->Emplace(MoveTemp(Group)).Id;
}

TResult<void> MGraph::Ungroup(FStringView Id) const
{
    TArray<FGraphGroup>* const Groups = GetGroups();
    const int32 Index = Groups == nullptr ? IndexNone : Groups->IndexOfByPredicate([Id](const FGraphGroup& Group)
    {
        return Group.Id == Id;
    });
    if (Index == IndexNone)
    {
        return MakeError("The graph has no group '{}'.", Id);
    }
    const FString Holder = (*Groups)[Index].Inside;
    Groups->RemoveAt(Index);
    VisitParts([Id, &Holder](const FString&, FVector2, FString& Inside)
    {
        if (Inside == Id)
        {
            Inside = Holder;
        }
    });
    return {};
}

TResult<void> MGraph::Remove(const TArray<FString>& Ids) const
{
    ENGINE_RETURN_IF_ERROR(CheckParts(Ids));
    const TArray<FString> All = AddInner(Ids);
    RemoveElements(*Kind.Nodes, [this, &All](int32 Index)
    {
        return All.Contains(GetNode(Index).Id);
    });
    RemoveElements(*Kind.Links, [this, &All](int32 Index)
    {
        const FGraphLink& Link = GetLink(Index);
        return All.Contains(Link.Id) || All.Contains(Link.From) || All.Contains(Link.To);
    });
    const auto RemoveFrom = [&All](auto* Parts)
    {
        for (int32 Index = Parts != nullptr ? Parts->Num() - 1 : IndexNone; Index >= 0; --Index)
        {
            if (All.Contains((*Parts)[Index].Id))
            {
                Parts->RemoveAt(Index);
            }
        }
    };
    RemoveFrom(GetComments());
    RemoveFrom(GetGroups());
    return {};
}

TResult<void> MGraph::Move(const TArray<FString>& Ids, FVector2 Way) const
{
    ENGINE_RETURN_IF_ERROR(CheckParts(Ids));
    VisitParts([&Ids, Way](const FString& Id, FVector2& Place, const FString&)
    {
        if (Ids.Contains(Id))
        {
            Place = Place + Way;
        }
    });
    for (int32 Index = 0; Index < GetLinkCount(); ++Index)
    {
        // The bends of a link go along when both its ends do
        FGraphLink& Link = GetLink(Index);
        if (Ids.Contains(Link.From) && Ids.Contains(Link.To))
        {
            for (FVector2& Bend : Link.Bends)
            {
                Bend = Bend + Way;
            }
        }
    }
    return {};
}

FString MGraph::Copy(const TArray<FString>& Ids) const
{
    const TArray<FString> All = AddInner(Ids);
    MStructObject Part = MStructObject(*Kind.Struct);
    const MGraph Copied = MGraph(Kind, Part.Get());
    for (int32 Index = 0; Index < GetNodeCount(); ++Index)
    {
        if (All.Contains(GetNode(Index).Id))
        {
            LReflectionLibrary::Copy(Kind.Nodes->List->Element, Copied.AddElement(*Kind.Nodes), GetElement(*Kind.Nodes, Index));
        }
    }
    for (int32 Index = 0; Index < GetLinkCount(); ++Index)
    {
        if (All.Contains(GetLink(Index).From) && All.Contains(GetLink(Index).To))
        {
            LReflectionLibrary::Copy(Kind.Links->List->Element, Copied.AddElement(*Kind.Links), GetElement(*Kind.Links, Index));
        }
    }
    const auto CopyParts = [&All](const auto* From, auto* To)
    {
        for (int32 Index = 0; From != nullptr && Index < From->Num(); ++Index)
        {
            if (All.Contains((*From)[Index].Id))
            {
                To->Add((*From)[Index]);
            }
        }
    };
    CopyParts(GetComments(), Copied.GetComments());
    CopyParts(GetGroups(), Copied.GetGroups());

    // What lies in a part that stays behind lies at the top of the copy
    Copied.VisitParts([&All](const FString&, FVector2, FString& Inside)
    {
        if (!All.Contains(Inside))
        {
            Inside.Clear();
        }
    });
    return LPropertyTextLibrary::WriteDocument(*Kind.Struct, Part.Get(), Kind.Name.GetText());
}

TResult<TArray<FString>> MGraph::Paste(FStringView Text, FVector2 Place, FStringView Inside) const
{
    if (!Inside.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(CheckParts({FString(Inside)}));
    }
    MStructObject Part = MStructObject(*Kind.Struct);
    if (const TResult<void> Read = LPropertyTextLibrary::ReadDocument(*Kind.Struct, Part.Get(), Text, Kind.Name.GetText()); Read.IsError())
    {
        return MakeError("The clipboard holds no parts of a {}.", Kind.Struct->DisplayName);
    }
    const MGraph Pasted = MGraph(Kind, Part.Get());
    for (int32 Index = 0; Index < Pasted.GetNodeCount(); ++Index)
    {
        // What lies in another part of the copy keeps its place
        if (Kind.CanAdd == nullptr || !Pasted.GetNode(Index).Inside.IsEmpty() || Kind.FindValue(Pasted.GetElement(*Kind.Nodes, Index)) == nullptr)
        {
            continue;
        }
        const int32 Last = GetNodeCount();
        LReflectionLibrary::Copy(Kind.Nodes->List->Element, AddElement(*Kind.Nodes), Pasted.GetElement(*Kind.Nodes, Index));
        const TResult<void> Fits = CheckHolder(Last, Inside);
        RemoveElements(*Kind.Nodes, [Last](int32 Each) { return Each == Last; });
        ENGINE_RETURN_IF_ERROR(Fits);
    }
    TOptional<FVector2> Corner;
    TMap<FString, FString> NewIds;
    Pasted.VisitParts([this, &Corner, &NewIds](const FString& Id, FVector2 At, const FString& Holder)
    {
        if (Holder.IsEmpty())
        {
            Corner = Corner.IsSet() ? FVector2(LMathLibrary::Min(Corner->X, At.X), LMathLibrary::Min(Corner->Y, At.Y)) : At;
        }
        NewIds.Add(Id, MakeId());
    });
    if (!Corner.IsSet())
    {
        return MakeError("The clipboard holds no parts of a {}.", Kind.Struct->DisplayName);
    }
    const FVector2 Way = Place - *Corner;
    TArray<FString> Added;
    Pasted.VisitParts([&NewIds, &Added, Way, Inside](FString& Id, FVector2& At, FString& Holder)
    {
        Id = NewIds.FindChecked(Id);
        if (Holder.IsEmpty())
        {
            At = At + Way;
            Holder = FString(Inside);
            Added.Add(Id);
        }
        else
        {
            Holder = NewIds.FindChecked(Holder);
        }
    });
    for (int32 Index = 0; Index < Pasted.GetNodeCount(); ++Index)
    {
        LReflectionLibrary::Copy(Kind.Nodes->List->Element, AddElement(*Kind.Nodes), Pasted.GetElement(*Kind.Nodes, Index));
    }
    for (int32 Index = 0; Index < Pasted.GetLinkCount(); ++Index)
    {
        FGraphLink& Link = Pasted.GetLink(Index);
        const FString* const From = NewIds.Find(Link.From);
        const FString* const To = NewIds.Find(Link.To);
        if (From == nullptr || To == nullptr)
        {
            continue;
        }
        const bool bMoved = Added.Contains(*From) && Added.Contains(*To);
        Link.Id = MakeId();
        Link.From = *From;
        Link.To = *To;
        for (FVector2& Bend : Link.Bends)
        {
            Bend = bMoved ? Bend + Way : Bend;
        }
        LReflectionLibrary::Copy(Kind.Links->List->Element, AddElement(*Kind.Links), Pasted.GetElement(*Kind.Links, Index));
    }
    if (GetComments() != nullptr)
    {
        GetComments()->Append(*Pasted.GetComments());
    }
    if (GetGroups() != nullptr)
    {
        GetGroups()->Append(*Pasted.GetGroups());
    }
    return Added;
}

TArray<FGraphProblem> MGraph::FindProblems() const
{
    TArray<FGraphProblem> Problems;
    TMap<FString, int32> Nodes;
    TArray<FGraphNodeDesc> Descs;
    for (int32 Index = 0; Index < GetNodeCount(); ++Index)
    {
        const FString& Id = GetNode(Index).Id;
        const FGraphNodeDesc& Desc = Descs.Emplace(Describe(Index));
        for (const FString& Message : Desc.Problems)
        {
            Problems.Add(FGraphProblem(Id, FString::Format("{} {}", Desc.Title, Message)));
        }
        if (Id.IsEmpty() || Nodes.Contains(Id))
        {
            Problems.Add(FGraphProblem(Id, FString::Format("{} has {} id", Desc.Title, Id.IsEmpty() ? "no" : "another node's")));
        }
        Nodes.Add(Id, Index);
    }
    for (int32 Index = 0; Index < GetLinkCount(); ++Index)
    {
        const FGraphLink& Link = GetLink(Index);
        const int32* const From = Nodes.Find(Link.From);
        const int32* const To = Nodes.Find(Link.To);
        if (From == nullptr || To == nullptr)
        {
            Problems.Add(FGraphProblem(Link.Id, "A link leads to a node that is gone"));
            continue;
        }

        // Nobody knows the pins of a node whose type no module has
        const FGraphNodeDesc& Start = Descs[*From];
        const FGraphNodeDesc& End = Descs[*To];
        const bool bKnown = Kind.FindValue(GetElement(*Kind.Nodes, *From)) != nullptr && Kind.FindValue(GetElement(*Kind.Nodes, *To)) != nullptr;
        const bool bOutGone = !Link.Out.IsEmpty() && Start.FindPin(Link.Out, false) == nullptr;
        const bool bInGone = !Link.In.IsEmpty() && End.FindPin(Link.In, true) == nullptr;
        if (bKnown && (bOutGone || bInGone))
        {
            Problems.Add(FGraphProblem(Link.Id, FString::Format("A link uses the {} '{}', which {} does not have", bOutGone ? "output" : "input",
                bOutGone ? Link.Out : Link.In, bOutGone ? Start.Title : End.Title)));
        }
    }
    if (Kind.Check != nullptr)
    {
        Kind.Check(Graph, Problems);
    }
    return Problems;
}

void* MGraph::AddElement(const FPropertyInfo& List) const
{
    void* const Elements = List.GetAddress(Graph);
    const int32 Count = List.List->GetNum(Elements);
    List.List->SetNum(Elements, Count + 1);
    return List.List->GetElement(Elements, Count);
}

void MGraph::RemoveElements(const FPropertyInfo& List, const TFunction<bool(int32 Index)>& ShouldRemove) const
{
    // Those that stay move to the front, in their order
    void* const Elements = List.GetAddress(Graph);
    const int32 Count = List.List->GetNum(Elements);
    TArray<int32> Kept;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (!ShouldRemove(Index))
        {
            Kept.Add(Index);
        }
    }
    for (int32 Place = 0; Place < Kept.Num(); ++Place)
    {
        if (Kept[Place] != Place)
        {
            LReflectionLibrary::Copy(List.List->Element, List.List->GetElement(Elements, Place), List.List->GetElement(Elements, Kept[Place]));
        }
    }
    List.List->SetNum(Elements, Kept.Num());
}

void MGraph::VisitParts(const TFunction<void(FString& Id, FVector2& Place, FString& Inside)>& Visit) const
{
    for (int32 Index = 0; Index < GetNodeCount(); ++Index)
    {
        FGraphNode& Node = GetNode(Index);
        Visit(Node.Id, Node.Place, Node.Inside);
    }
    const auto VisitAll = [&Visit](auto* Parts)
    {
        for (int32 Index = 0; Parts != nullptr && Index < Parts->Num(); ++Index)
        {
            Visit((*Parts)[Index].Id, (*Parts)[Index].Place, (*Parts)[Index].Inside);
        }
    };
    VisitAll(GetComments());
    VisitAll(GetGroups());
}

bool MGraph::HasPart(FStringView Id) const
{
    bool bFound = FindLink(Id) != IndexNone;
    VisitParts([Id, &bFound](const FString& Each, FVector2, const FString&)
    {
        bFound = bFound || Each == Id;
    });
    return bFound;
}

FString MGraph::MakeId() const
{
    FString Id;
    do
    {
        Id = LPropertyIdsLibrary::Make();
    }
    while (HasPart(Id));
    return Id;
}

TArray<FString> MGraph::AddInner(const TArray<FString>& Ids) const
{
    // A part can lie in one that comes later, so this looks until it finds no more
    TArray<FString> All = Ids;
    int32 Before = 0;
    while (Before != All.Num())
    {
        Before = All.Num();
        VisitParts([&All](const FString& Id, FVector2, const FString& Inside)
        {
            if (!Inside.IsEmpty() && All.Contains(Inside) && !All.Contains(Id))
            {
                All.Add(Id);
            }
        });
    }
    return All;
}

TResult<void> MGraph::CheckParts(const TArray<FString>& Ids) const
{
    for (const FString& Id : Ids)
    {
        if (!HasPart(Id))
        {
            return MakeError("The graph has no part '{}'.", Id);
        }
    }
    return Ids.IsEmpty() ? MakeError("Nothing is chosen.") : TResult<void>();
}
