#include "GameUI/Libraries/LWidgetTreesLibrary.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

FString LWidgetTreesLibrary::GetCategory(const FWidgetTree& Tree, FStringView Path)
{
    return Tree.Category.IsEmpty() ? LPathLibrary::GetBaseFileName(Path) : Tree.Category;
}

int32 LWidgetTreesLibrary::GetDepth(const FWidgetTree& Tree, int32 Index)
{
    int32 Depth = 0;
    for (int32 At = Tree.Nodes[Index].ParentIndex; At >= 0; At = Tree.Nodes[At].ParentIndex)
    {
        ++Depth;
    }
    return Depth;
}

bool LWidgetTreesLibrary::IsInside(const FWidgetTree& Tree, int32 Index, int32 Parent)
{
    for (int32 At = Index; At >= 0; At = Tree.Nodes[At].ParentIndex)
    {
        if (At == Parent)
        {
            return true;
        }
    }
    return false;
}

FString LWidgetTreesLibrary::MakeName(const FWidgetTree& Tree, FStringView Base, int32 Except)
{
    const auto IsTaken = [&Tree, Except](FStringView Name)
    {
        for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
        {
            if (Index != Except && Tree.Nodes[Index].Name == Name)
            {
                return true;
            }
        }
        return false;
    };
    FString Name = FString(Base);
    for (int32 Number = 2; IsTaken(Name); ++Number)
    {
        Name = FString::Format("{}{}", Base, Number);
    }
    return Name;
}

TArray<TArray<int32>> LWidgetTreesLibrary::GetChildren(const FWidgetTree& Tree)
{
    TArray<TArray<int32>> Children;
    Children.SetNum(Tree.Nodes.Num() + 1);
    for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
    {
        Children[GetList(Tree, Tree.Nodes[Index].ParentIndex)].Add(Index);
    }
    return Children;
}

int32 LWidgetTreesLibrary::Order(FWidgetTree& Tree, const TArray<TArray<int32>>& Children, int32 Follow)
{
    // Each widget, then the widgets in it, so a parent always comes first
    TArray<FWidgetNode> Nodes;
    int32 Followed = IndexNone;
    const auto Take = [&](const auto& Self, int32 List, int32 Parent) -> void
    {
        for (const int32 Index : Children[List])
        {
            const int32 Place = Nodes.Add(Tree.Nodes[Index]);
            Nodes[Place].ParentIndex = Parent;
            Followed = Index == Follow ? Place : Followed;
            Self(Self, Index, Place);
        }
    };
    Take(Take, Tree.Nodes.Num(), -1);
    Tree.Nodes = MoveTemp(Nodes);
    return Followed;
}

int32 LWidgetTreesLibrary::Add(FWidgetTree& Tree, FWidgetNode Node, int32 Parent)
{
    Node.Name = MakeName(Tree, Node.Name);
    Node.ParentIndex = Parent;
    const int32 Added = Tree.Nodes.Add(MoveTemp(Node));
    return Order(Tree, GetChildren(Tree), Added);
}

void LWidgetTreesLibrary::Remove(FWidgetTree& Tree, int32 Index)
{
    TArray<TArray<int32>> Children = GetChildren(Tree);
    Children[GetList(Tree, Tree.Nodes[Index].ParentIndex)].Remove(Index);
    (void)Order(Tree, Children, IndexNone);
}

int32 LWidgetTreesLibrary::CopyInto(FWidgetTree& Tree, const TArray<TArray<int32>>& Children, int32 Index, int32 Parent)
{
    FWidgetNode Copy = Tree.Nodes[Index];
    Copy.Name = MakeName(Tree, Copy.Name);
    Copy.ParentIndex = Parent;
    if (Copy.Object.Make != nullptr)
    {
        // An object of its own, so a change of the copy leaves the first as it is
        const FWidgetObject Source = Copy.Object;
        Copy.Object = Source.Make();
        for (const FPropertyInfo& Property : Source.Struct->Properties)
        {
            LReflectionLibrary::Copy(Property, Copy.Object.Object, Source.Object);
        }
    }
    const int32 Place = Tree.Nodes.Add(MoveTemp(Copy));
    for (const int32 Child : Children[Index])
    {
        (void)CopyInto(Tree, Children, Child, Place);
    }
    return Place;
}

int32 LWidgetTreesLibrary::Duplicate(FWidgetTree& Tree, int32 Index)
{
    const int32 Parent = Tree.Nodes[Index].ParentIndex;
    const int32 Copy = CopyInto(Tree, GetChildren(Tree), Index, Parent);
    TArray<TArray<int32>> Children = GetChildren(Tree);
    TArray<int32>& Siblings = Children[GetList(Tree, Parent)];
    Siblings.Remove(Copy);
    Siblings.Insert(Copy, Siblings.Find(Index) + 1);
    return Order(Tree, Children, Copy);
}

int32 LWidgetTreesLibrary::PutIn(FWidgetTree& Tree, int32 Index, int32 Parent)
{
    if (Parent == Tree.Nodes[Index].ParentIndex || IsInside(Tree, Parent, Index))
    {
        return Index;
    }
    TArray<TArray<int32>> Children = GetChildren(Tree);
    Children[GetList(Tree, Tree.Nodes[Index].ParentIndex)].Remove(Index);
    Children[GetList(Tree, Parent)].Add(Index);
    return Order(Tree, Children, Index);
}

int32 LWidgetTreesLibrary::MoveBy(FWidgetTree& Tree, int32 Index, int32 Step)
{
    TArray<TArray<int32>> Children = GetChildren(Tree);
    TArray<int32>& Siblings = Children[GetList(Tree, Tree.Nodes[Index].ParentIndex)];
    const int32 Place = Siblings.Find(Index);
    const int32 Next = LMathLibrary::Clamp(Place + Step, 0, Siblings.Num() - 1);
    Siblings.RemoveAt(Place);
    Siblings.Insert(Index, Next);
    return Order(Tree, Children, Index);
}
