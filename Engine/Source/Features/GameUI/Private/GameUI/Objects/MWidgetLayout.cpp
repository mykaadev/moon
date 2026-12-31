#include "GameUI/Objects/MWidgetLayout.h"

#include "Core/Misc/Libraries/LHashLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Objects/MWidgetWords.h"

// How far one step of the mouse wheel scrolls, in units of the screen
static constexpr float WheelStep = 48.0f;

// How much farther a button to the side counts than one straight ahead, when the focus moves in a direction
static constexpr float SideWeight = 3.0f;

uint64 MWidgetLayout::MakeId(uint64 Outer, int32 Index)
{
    return LHashLibrary::Bytes(Outer, TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Index), sizeof(Index)));
}

void MWidgetLayout::Arrange(const FWidgetLayoutInput& Input)
{
    Tree = &Input.Tree;
    PlaceAll(Input);
    FindFocused();
    if (bShowFocus && ShowFocused())
    {
        // A list scrolled to the button, so what is inside it moved
        PlaceAll(Input);
    }
    bShowFocus = false;
    const auto ToPoints = [&Input](FWidgetRect& Rect)
    {
        Rect.Position *= Input.Scale;
        Rect.Size *= Input.Scale;
    };
    for (FWidgetPlace& Place : Places)
    {
        ToPoints(Place.Rect);
        ToPoints(Place.Around);
    }
    for (FWidgetRect& Clip : Clips)
    {
        ToPoints(Clip);
    }
}

void MWidgetLayout::Reset()
{
    if (Wanted.Name.IsEmpty())
    {
        Wanted = GetButton(Focused);
    }
    Tree = nullptr;
    Places.Clear();
    Values.Clear();
    Clips.Clear();
    Scrolls.Clear();
    Focused = IndexNone;
}

void MWidgetLayout::PlaceAll(const FWidgetLayoutInput& Input)
{
    Places.Clear();
    Clips.Clear();
    Values.Clear();
    Values.Emplace(Input.Found, Input.Localization, &Values);
    Values.Emplace(Input.Given, Input.Localization, &Values, 0);
    for (FScroll& Scroll : Scrolls)
    {
        Scroll.Place = IndexNone;
    }
    FInside Screen;
    Screen.Values = 1;
    Screen.Box = GetSafeBox(Input);
    Screen.bWholeScreen = true;
    PlaceNodes(Input, 0, Input.Tree.Nodes.Num(), Screen);
}

FWidgetRect MWidgetLayout::GetSafeBox(const FWidgetLayoutInput& Input)
{
    const bool bAll = Input.Safe.Size.X <= 0.0f || Input.Safe.Size.Y <= 0.0f;
    FWidgetRect Box;
    Box.Position = bAll ? FVector2::Zero() : Input.Safe.Position / Input.Scale;
    Box.Size = (bAll ? Input.Size : Input.Safe.Size) / Input.Scale;
    return Box;
}

bool MWidgetLayout::CoversScreen(const FWidgetNode& Node, const FInside& Inside)
{
    return Inside.bWholeScreen && Node.Anchor == EWidgetAnchor::Fill && Node.Offset == FVector2::Zero() && Node.Follow.IsEmpty();
}

void MWidgetLayout::PlaceNodes(const FWidgetLayoutInput& Input, int32 First, int32 End, const FInside& Inside)
{
    for (int32 Node = First; Node < End;)
    {
        const int32 Next = LWidgetTreesLibrary::GetEnd(Input.Tree, Node);
        const int32 Place = PlaceNode(Input, Node, Inside);
        if (Next > Node + 1 && Places[Place].Rect.bShown)
        {
            PlaceInside(Input, Node + 1, Next, Place, Inside);
        }
        Node = Next;
    }
}

int32 MWidgetLayout::PlaceNode(const FWidgetLayoutInput& Input, int32 Index, const FInside& Inside)
{
    const FWidgetNode& Node = Input.Tree.Nodes[Index];
    const FWidgetContent* const What = Node.What.Get();
    const FWidgetValues& Read = Values[Inside.Values];

    // A widget that follows a point keeps to its anchor around it, and hides while nothing gives the point
    const FVector2* const Point = Read.FindPoint(Node.Follow);
    FWidgetPlace Place;
    Place.Node = Index;
    Place.Parent = Inside.Parent;
    Place.Item = Inside.Item;
    Place.Values = Inside.Values;
    Place.Clip = Inside.Clip;
    Place.Id = MakeId(Inside.Id, Index);
    const bool bShown = Read.IsOn(Node.Visible) && (Node.Follow.IsEmpty() || Point != nullptr);
    const bool bRead = bShown && (Inside.bInView || Point != nullptr);
    if (bRead && What != nullptr && What->FindText() != nullptr)
    {
        Place.Words = Input.Words.Fill(Index, Read);
    }

    // A width or a height of 0 is that of what it holds
    FVector2 Size = Node.Size;
    if (bRead && What != nullptr && (Size.X <= 0.0f || Size.Y <= 0.0f))
    {
        const FVector2 Held = What->FindText() == nullptr ? What->Measure(Read) : Input.MeasureText ? Input.MeasureText(Node, Place.Words) : FVector2();
        Size = FVector2(Size.X > 0.0f ? Size.X : Held.X, Size.Y > 0.0f ? Size.Y : Held.Y);
    }
    Place.Around = Inside.Box;
    if (Point != nullptr)
    {
        Place.Around = FWidgetRect();
        Place.Around.Position = *Point / Input.Scale;
    }
    if (CoversScreen(Node, Inside))
    {
        // A background goes on behind a notch; what is inside it does not
        Place.Around.Position = FVector2::Zero();
        Place.Around.Size = Input.Size / Input.Scale;
    }
    Place.Rect = LWidgetLayoutLibrary::Place(Place.Around, Node.Anchor, Node.Offset, Size);
    Place.Rect.bShown = bShown;
    return Places.Add(MoveTemp(Place));
}

void MWidgetLayout::PlaceInside(const FWidgetLayoutInput& Input, int32 First, int32 End, int32 Place, const FInside& Inside)
{
    const FWidgetContent* const What = Input.Tree.Nodes[First - 1].What.Get();
    const FWidgetRect Box = CoversScreen(Input.Tree.Nodes[First - 1], Inside) ? GetSafeBox(Input) : Places[Place].Rect;
    TArray<FWidgetSlot> Slots;
    if (What != nullptr)
    {
        What->PlaceInside(Box, Values[Inside.Values], Slots);
    }
    else
    {
        Slots.Emplace(Box);
    }
    FInside Next = Inside;
    Next.Parent = Place;
    Next.bWholeScreen = CoversScreen(Input.Tree.Nodes[First - 1], Inside);
    float Scrolled = 0.0f;
    if (What != nullptr && What->Scrolls())
    {
        float Height = 0.0f;
        for (const FWidgetSlot& Slot : Slots)
        {
            Height = LMathLibrary::Max(Height, Slot.Box.Position.Y + Slot.Box.Size.Y - Box.Position.Y);
        }
        Scrolled = UpdateScroll(Places[Place].Id, Place, Height).Offset;
        Next.Clip = Clips.Add(Inside.Clip != IndexNone ? LWidgetLayoutLibrary::GetShared(Box, Clips[Inside.Clip]) : Box);
    }
    for (FWidgetSlot& Slot : Slots)
    {
        Slot.Box.Position.Y -= Scrolled;
        Slot.Box.bShown = true;
        Next.Item = Slot.Item;
        Next.Box = Slot.Box;
        Next.Id = MakeId(Places[Place].Id, Slot.Item);
        Next.Values = Inside.Values;
        if (Slot.Values != nullptr)
        {
            Next.Values = Values.Num();
            Values.Emplace(*Slot.Values, Input.Localization, &Values, Inside.Values);
        }
        if (Next.Clip != IndexNone)
        {
            const FWidgetRect Seen = LWidgetLayoutLibrary::GetShared(Slot.Box, Clips[Next.Clip]);
            Next.bInView = Seen.Size.X > 0.0f && Seen.Size.Y > 0.0f;
        }
        PlaceNodes(Input, First, End, Next);
    }
}

const MWidgetLayout::FScroll& MWidgetLayout::UpdateScroll(uint64 Id, int32 Place, float Height)
{
    FScroll* Scroll = Scrolls.FindByPredicate([Id](const FScroll& Known) { return Known.Id == Id; });
    if (Scroll == nullptr)
    {
        Scroll = &Scrolls.Emplace();
        Scroll->Id = Id;
    }
    Scroll->Place = Place;
    Scroll->Height = Height;
    Scroll->Shown = Places[Place].Rect.Size.Y;
    Scroll->Offset = LMathLibrary::Clamp(Scroll->Offset, 0.0f, LMathLibrary::Max(Height - Places[Place].Rect.Size.Y, 0.0f));
    return *Scroll;
}

int32 MWidgetLayout::FindPlace(int32 Node) const
{
    return Places.IndexOfByPredicate([Node](const FWidgetPlace& Place) { return Place.Node == Node; });
}

int32 MWidgetLayout::FindAt(FVector2 Point, const TFunction<bool(const FWidgetPlace&)>& Matches) const
{
    // Later widgets are drawn over the ones before
    for (int32 Index = Places.Num() - 1; Index >= 0; --Index)
    {
        const FWidgetPlace& Place = Places[Index];
        const FWidgetRect* const Clip = FindClip(Place);
        if (Place.Rect.bShown && Place.Rect.Contains(Point) && (Clip == nullptr || Clip->Contains(Point)) && Matches(Place))
        {
            return Index;
        }
    }
    return IndexNone;
}

int32 MWidgetLayout::FindHoldableAt(FVector2 Point, bool bFinger) const
{
    return FindAt(Point, [this, bFinger](const FWidgetPlace& Place)
    {
        const FWidgetNode& Node = Tree->Nodes[Place.Node];
        return (Node.What.IsSet() && Node.What.Get()->TakesPresses()) || (bFinger && HasMore(Place));
    });
}

bool MWidgetLayout::CanScrollAt(FVector2 Point) const
{
    return FindAt(Point, [this](const FWidgetPlace& Place) { return HasMore(Place); }) != IndexNone;
}

bool MWidgetLayout::HasMore(const FWidgetPlace& Place) const
{
    return Scrolls.ContainsByPredicate([&Place](const FScroll& Known)
    {
        return Known.Id == Place.Id && Known.Place != IndexNone && Known.Height > Known.Shown;
    });
}

int32 MWidgetLayout::FindById(uint64 Id) const
{
    return Places.IndexOfByPredicate([Id](const FWidgetPlace& Place) { return Place.Id == Id && Place.Rect.bShown; });
}

bool MWidgetLayout::ScrollAround(int32 At, float Units)
{
    for (; At != IndexNone; At = Places[At].Parent)
    {
        FScroll* const Scroll = Scrolls.FindByPredicate([At](const FScroll& Known) { return Known.Place == At; });
        if (Scroll != nullptr && Scroll->Height > Scroll->Shown)
        {
            Scroll->Offset += Units;
            return true;
        }
    }
    return false;
}

int32 MWidgetLayout::FindButtonAt(FVector2 Point) const
{
    return FindAt(Point, [this](const FWidgetPlace& Place)
    {
        return Tree->Nodes[Place.Node].IsButton();
    });
}

FWidgetButton MWidgetLayout::GetButton(int32 Place) const
{
    FWidgetButton Button;
    if (!Places.IsValidIndex(Place))
    {
        return Button;
    }
    Button.Name = Tree->Nodes[Places[Place].Node].Name;
    for (int32 At = Place; At != IndexNone; At = Places[At].Parent)
    {
        if (Places[At].Item != IndexNone)
        {
            FWidgetButton::FItem& Item = Button.Items.Emplace();
            Item.List = Tree->Nodes[Places[Places[At].Parent].Node].Name;
            Item.Index = Places[At].Item;
        }
    }
    return Button;
}

bool MWidgetLayout::IsShownButton(int32 Place) const
{
    return Places[Place].Rect.bShown && Tree->Nodes[Places[Place].Node].IsButton();
}

bool MWidgetLayout::IsFocused(int32 Place) const
{
    for (int32 At = Place; At != IndexNone && Focused != IndexNone; At = Places[At].Parent)
    {
        if (At == Focused)
        {
            return true;
        }
    }
    return false;
}

void MWidgetLayout::Focus(int32 Place)
{
    Focused = Place;
    FocusedBefore = Places[Place];
    Wanted = FWidgetButton();
}

void MWidgetLayout::Focus(FStringView Name, int32 Item)
{
    for (int32 Place = 0; Place < Places.Num(); ++Place)
    {
        if (IsShownButton(Place) && Tree->Nodes[Places[Place].Node].Name == Name && (Item == IndexNone || GetButton(Place).GetItem() == Item))
        {
            Focus(Place);
            bShowFocus = true;
            return;
        }
    }

    // It does not show yet, such as an item that the game adds in this frame
    Wanted = FWidgetButton();
    Wanted.Name = FString(Name);
    if (Item != IndexNone)
    {
        Wanted.Items.Emplace().Index = Item;
    }
}

void MWidgetLayout::ClearFocus()
{
    Focused = IndexNone;
    FocusedBefore = FWidgetPlace();
    Wanted = FWidgetButton();
}

void MWidgetLayout::FindFocused()
{
    if (!Wanted.Name.IsEmpty())
    {
        const FWidgetButton Asked = Wanted;
        Focus(Asked.Name, Asked.GetItem());
        Wanted = FWidgetButton();
        if (Focused != IndexNone)
        {
            return;
        }
    }

    // The same button, or else the one of the item that took its place, or the last of the list
    const bool bHad = Focused != IndexNone;
    Focused = IndexNone;
    for (int32 Place = 0; bHad && Place < Places.Num(); ++Place)
    {
        if (Places[Place].Node != FocusedBefore.Node || !IsShownButton(Place))
        {
            continue;
        }
        if (Places[Place].Id == FocusedBefore.Id)
        {
            Focused = Place;
            break;
        }
        Focused = Places[Place].Item <= FocusedBefore.Item ? Place : Focused;
    }
    if (Focused != IndexNone)
    {
        FocusedBefore = Places[Focused];
    }
}

void MWidgetLayout::MoveFocus(int32 Step)
{
    TArray<int32> Buttons;
    for (int32 Place = 0; Place < Places.Num(); ++Place)
    {
        if (IsShownButton(Place))
        {
            Buttons.Add(Place);
        }
    }
    if (Buttons.IsEmpty())
    {
        Focused = IndexNone;
        return;
    }
    const int32 At = Buttons.Find(Focused);
    const int32 Next = At == IndexNone ? 0 : ((At + Step) % Buttons.Num() + Buttons.Num()) % Buttons.Num();
    bShowFocus |= Buttons[Next] != Focused;
    Focus(Buttons[Next]);
}

void MWidgetLayout::MoveFocusTowards(FVector2 Direction)
{
    if (!Places.IsValidIndex(Focused))
    {
        MoveFocus(0);
        return;
    }
    const auto GetMiddle = [this](int32 Place)
    {
        return Places[Place].Rect.Position + Places[Place].Rect.Size * 0.5f;
    };
    const FVector2 From = GetMiddle(Focused);
    int32 Best = IndexNone;
    float BestFar = 0.0f;
    for (int32 Place = 0; Place < Places.Num(); ++Place)
    {
        const FVector2 Way = GetMiddle(Place) - From;
        const float Ahead = Way.X * Direction.X + Way.Y * Direction.Y;
        const float Aside = LMathLibrary::Abs(Way.X * Direction.Y - Way.Y * Direction.X);
        const float Far = Ahead + Aside * SideWeight;
        if (Place != Focused && Ahead > 0.5f && IsShownButton(Place) && (Best == IndexNone || Far < BestFar))
        {
            Best = Place;
            BestFar = Far;
        }
    }
    if (Best != IndexNone)
    {
        Focus(Best);
        bShowFocus = true;
    }
}

bool MWidgetLayout::ShowFocused()
{
    if (Focused == IndexNone)
    {
        return false;
    }

    // From the inside out: each list scrolls just enough, and that moves the button for the next one
    bool bMoved = false;
    float Top = Places[Focused].Rect.Position.Y;
    const float Height = Places[Focused].Rect.Size.Y;
    for (int32 At = Places[Focused].Parent; At != IndexNone; At = Places[At].Parent)
    {
        FScroll* const Scroll = Scrolls.FindByPredicate([At](const FScroll& Known) { return Known.Place == At; });
        if (Scroll == nullptr)
        {
            continue;
        }
        const FWidgetRect& Box = Places[At].Rect;
        const float Below = LMathLibrary::Max(Top + Height - Box.Position.Y - Box.Size.Y, 0.0f);
        const float By = Top < Box.Position.Y ? Top - Box.Position.Y : Below;
        Scroll->Offset += By;
        Top -= By;
        bMoved |= By != 0.0f;
    }
    return bMoved;
}

void MWidgetLayout::Scroll(FVector2 Point, float Turn)
{
    if (Turn == 0.0f || Tree == nullptr)
    {
        return;
    }
    const auto FindScroll = [this](const FWidgetPlace& Place)
    {
        return Scrolls.FindByPredicate([this, &Place](const FScroll& Known) { return Known.Place != IndexNone && &Places[Known.Place] == &Place; });
    };
    const int32 Under = FindAt(Point, [&FindScroll](const FWidgetPlace& Place) { return FindScroll(Place) != nullptr; });
    if (Under != IndexNone)
    {
        FindScroll(Places[Under])->Offset -= Turn * WheelStep;
    }
}
