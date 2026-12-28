#include "Rendering/Objects/MSceneGroups.h"

MSceneGroups::MSceneGroups()
{
    for (int32& Root : Roots)
    {
        Root = IndexNone;
    }
}

void MSceneGroups::Set(int32 Number, const FMember& Member)
{
    ENGINE_CHECKF(Number >= 0, "A member needs a number.");
    if (Number >= Records.Num())
    {
        Records.SetNum(Number + 1);
    }
    FRecord& Record = Records[Number];
    if (Record.bSet && Record.Member == Member)
    {
        return;
    }
    Record.bMoves = Record.bSet && (Record.bMoves || Record.Member.Center != Member.Center);
    Record.bSet = true;
    Record.Member = Member;
    MarkMember(Number);
}

void MSceneGroups::Remove(int32 Number)
{
    if (Records.IsValidIndex(Number) && Records[Number].bSet)
    {
        Records[Number].bSet = false;
        MarkMember(Number);
    }
}

void MSceneGroups::Update()
{
    if (ChangedMembers.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("Render.SceneGroups");
    TArray<int32> Arrivals[2 * SizeCount];
    for (const int32 Number : ChangedMembers)
    {
        FRecord& Record = Records[Number];
        Record.bChanged = false;
        const int32 Tree = GetTree(Record);
        if (Record.Group != IndexNone)
        {
            // Most of what changes stays in the same part of the world
            if (Record.bSet && FindLeaf(Tree, Record.Member.Center) == GroupNodes[Record.Group])
            {
                MarkGroup(Record.Group);
                continue;
            }
            TakeFromGroup(Number);
        }
        if (Record.bSet)
        {
            Arrivals[Tree].Add(Number);
        }
    }
    ChangedMembers.Clear();
    for (int32 Tree = 0; Tree < 2 * SizeCount; ++Tree)
    {
        if (Arrivals[Tree].IsEmpty())
        {
            continue;
        }
        if (Roots[Tree] == IndexNone)
        {
            Roots[Tree] = TakeNode(IndexNone);
            Build(Roots[Tree], Arrivals[Tree], 0, Arrivals[Tree].Num());
        }
        else
        {
            Insert(Roots[Tree], Arrivals[Tree], 0, Arrivals[Tree].Num());
        }
    }
    for (const int32 Index : ChangedGroups)
    {
        MeasureGroup(Index);
    }
}

void MSceneGroups::FinishChanges()
{
    for (const int32 Index : ChangedGroups)
    {
        GroupMarks[Index] = 0;
    }
    ChangedGroups.Clear();
}

void MSceneGroups::MarkMember(int32 Number)
{
    if (!Records[Number].bChanged)
    {
        Records[Number].bChanged = true;
        ChangedMembers.Add(Number);
    }
}

void MSceneGroups::MarkGroup(int32 Index)
{
    if (GroupMarks[Index] == 0)
    {
        GroupMarks[Index] = 1;
        ChangedGroups.Add(Index);
    }
}

int32 MSceneGroups::GetTree(const FRecord& Record)
{
    // One large thing among small ones would make their group as large as itself
    int32 Size = 0;
    for (float Largest = SmallestSize; Size < SizeCount - 1 && Record.Member.Radius > Largest; Largest *= SizeStep)
    {
        ++Size;
    }
    return Record.bMoves ? SizeCount + Size : Size;
}

int32 MSceneGroups::FindLeaf(int32 Tree, const FVector& Place) const
{
    int32 Node = Roots[Tree];
    while (Node != IndexNone && !Nodes[Node].IsLeaf())
    {
        Node = Place[Nodes[Node].Axis] < Nodes[Node].Cut ? Nodes[Node].Low : Nodes[Node].High;
    }
    return Node;
}

void MSceneGroups::Insert(int32 Node, TArray<int32>& Numbers, int32 First, int32 End)
{
    if (First == End)
    {
        return;
    }
    const FNode Part = Nodes[Node];
    if (!Part.IsLeaf())
    {
        // Those of the lower half come first
        int32 Middle = First;
        for (int32 Index = First; Index < End; ++Index)
        {
            if (Records[Numbers[Index]].Member.Center[Part.Axis] < Part.Cut)
            {
                const int32 Number = Numbers[Index];
                Numbers[Index] = Numbers[Middle];
                Numbers[Middle++] = Number;
            }
        }
        Insert(Part.Low, Numbers, First, Middle);
        Insert(Part.High, Numbers, Middle, End);
        return;
    }
    const FGroup& Group = Groups[Part.Group];
    if (static_cast<int32>(Group.Count) + End - First <= MostMembers)
    {
        for (int32 Index = First; Index < End; ++Index)
        {
            AddToGroup(Part.Group, Numbers[Index]);
        }
        return;
    }

    // Too many for one group: all of them are shared out again
    TArray<int32> All;
    All.Reserve(static_cast<int32>(Group.Count) + End - First);
    for (uint32 Place = 0; Place < Group.Count; ++Place)
    {
        All.Add(static_cast<int32>(Group.Members[Place]));
    }
    for (int32 Index = First; Index < End; ++Index)
    {
        All.Add(Numbers[Index]);
    }
    FreeGroup(Part.Group);
    Nodes[Node].Group = IndexNone;
    Build(Node, All, 0, All.Num());
}

void MSceneGroups::Build(int32 Node, TArray<int32>& Numbers, int32 First, int32 End)
{
    const int32 Count = End - First;
    if (Count <= MostMembers)
    {
        const int32 Group = TakeGroup(Node);
        Nodes[Node].Group = Group;
        for (int32 Index = First; Index < End; ++Index)
        {
            AddToGroup(Group, Numbers[Index]);
        }
        return;
    }

    // Each half gets enough for whole groups, so that no group is left nearly empty
    const int32 GroupCount = (Count + UsualMembers - 1) / UsualMembers;
    const int32 LowCount = static_cast<int32>(static_cast<int64>(Count) * (GroupCount / 2) / GroupCount);
    const int32 Middle = First + LowCount;
    const int32 Axis = FindLongestAxis(Numbers, First, End);
    Numbers.SelectNth(First, Middle, End, [this, Axis](int32 A, int32 B)
    {
        return Records[A].Member.Center[Axis] < Records[B].Member.Center[Axis];
    });
    const float Cut = Records[Numbers[Middle]].Member.Center[Axis];
    const int32 Low = TakeNode(Node);
    const int32 High = TakeNode(Node);
    FNode& Part = Nodes[Node];
    Part.Low = Low;
    Part.High = High;
    Part.Axis = Axis;
    Part.Cut = Cut;
    Build(Low, Numbers, First, Middle);
    Build(High, Numbers, Middle, End);
}

int32 MSceneGroups::FindLongestAxis(const TArray<int32>& Numbers, int32 First, int32 End) const
{
    int32 Longest = 0;
    float Most = -1.0f;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        float Low = LMathLibrary::MaxFloat;
        float High = -LMathLibrary::MaxFloat;
        for (int32 Index = First; Index < End; ++Index)
        {
            const float Place = Records[Numbers[Index]].Member.Center[Axis];
            Low = LMathLibrary::Min(Low, Place);
            High = LMathLibrary::Max(High, Place);
        }
        if (High - Low > Most)
        {
            Most = High - Low;
            Longest = Axis;
        }
    }
    return Longest;
}

void MSceneGroups::AddToGroup(int32 Group, int32 Number)
{
    FGroup& Into = Groups[Group];
    Into.Members[Into.Count++] = static_cast<uint32>(Number);
    Records[Number].Group = Group;
    MarkGroup(Group);
}

void MSceneGroups::TakeFromGroup(int32 Number)
{
    const int32 Index = Records[Number].Group;
    FGroup& Group = Groups[Index];
    for (uint32 Place = 0; Place < Group.Count; ++Place)
    {
        if (Group.Members[Place] == static_cast<uint32>(Number))
        {
            Group.Members[Place] = Group.Members[--Group.Count];
            break;
        }
    }
    Records[Number].Group = IndexNone;
    MarkGroup(Index);

    // Two halves that would fill half a group together become one, and an empty half goes
    const int32 Node = GroupNodes[Index];
    const int32 Parent = Nodes[Node].Parent;
    if (Parent == IndexNone)
    {
        return;
    }
    const FNode& Other = Nodes[Nodes[Parent].Low == Node ? Nodes[Parent].High : Nodes[Parent].Low];
    if (Group.Count == 0 || (Other.IsLeaf() && Group.Count + Groups[Other.Group].Count <= MostMembers / 2))
    {
        Dissolve(Node);
    }
}

void MSceneGroups::Dissolve(int32 Node)
{
    const int32 Parent = Nodes[Node].Parent;
    const int32 Index = Nodes[Parent].Low == Node ? Nodes[Parent].High : Nodes[Parent].Low;
    const FNode Other = Nodes[Index];
    const FGroup Left = Groups[Nodes[Node].Group];
    FreeGroup(Nodes[Node].Group);
    for (uint32 Place = 0; Place < Left.Count; ++Place)
    {
        AddToGroup(Other.Group, static_cast<int32>(Left.Members[Place]));
    }
    Nodes[Parent].Low = Other.Low;
    Nodes[Parent].High = Other.High;
    Nodes[Parent].Group = Other.Group;
    Nodes[Parent].Axis = Other.Axis;
    Nodes[Parent].Cut = Other.Cut;
    if (Other.IsLeaf())
    {
        GroupNodes[Other.Group] = Parent;
    }
    else
    {
        Nodes[Other.Low].Parent = Parent;
        Nodes[Other.High].Parent = Parent;
    }
    FreeNodes.Add(Node);
    FreeNodes.Add(Index);
}

void MSceneGroups::MeasureGroup(int32 Index)
{
    FGroup& Group = Groups[Index];
    FVector Low(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector High = -Low;
    Group.LargestRadius = 0.0f;
    Group.Kinds = 0;
    for (uint32 Place = 0; Place < Group.Count; ++Place)
    {
        const FMember& Member = Records[static_cast<int32>(Group.Members[Place])].Member;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            Low[Axis] = LMathLibrary::Min(Low[Axis], Member.Center[Axis] - Member.Radius);
            High[Axis] = LMathLibrary::Max(High[Axis], Member.Center[Axis] + Member.Radius);
        }
        Group.LargestRadius = LMathLibrary::Max(Group.LargestRadius, Member.Radius);
        Group.Kinds |= Member.Kinds;
    }
    Group.Center = Group.Count > 0 ? (Low + High) * 0.5f : FVector::Zero();
    Group.Radius = 0.0f;
    for (uint32 Place = 0; Place < Group.Count; ++Place)
    {
        const FMember& Member = Records[static_cast<int32>(Group.Members[Place])].Member;
        Group.Radius = LMathLibrary::Max(Group.Radius, (Member.Center - Group.Center).Length() + Member.Radius);
    }

    // A little more than it needs, so that a test of the group never fails by rounding where one of a member passes
    Group.Radius += 1.0f + Group.Radius * 1.0e-4f;
}

int32 MSceneGroups::TakeNode(int32 Parent)
{
    const int32 Node = FreeNodes.IsEmpty() ? Nodes.Add(FNode()) : FreeNodes.Pop();
    Nodes[Node] = FNode();
    Nodes[Node].Parent = Parent;
    return Node;
}

int32 MSceneGroups::TakeGroup(int32 Node)
{
    if (FreeGroups.IsEmpty())
    {
        FreeGroups.Add(Groups.Add(FGroup()));
        GroupNodes.Add(IndexNone);
        GroupMarks.Add(0);
    }
    const int32 Index = FreeGroups.Pop();
    GroupNodes[Index] = Node;
    return Index;
}

void MSceneGroups::FreeGroup(int32 Index)
{
    Groups[Index].Count = 0;
    GroupNodes[Index] = IndexNone;
    FreeGroups.Add(Index);
    MarkGroup(Index);
}
