#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"

#include "Core/Strings/Libraries/LTextSearchLibrary.h"

/** The height of a row with the space to the next one */
static constexpr float RowHeight = 46.0f;

/** The least space between two columns, where the lines are */
static constexpr float LeastGap = 50.0f;

/** The length of a part of a line, and the fewest and the most parts */
static constexpr float PartLength = 10.0f;
static constexpr float LeastParts = 12.0f;
static constexpr float MostParts = 64.0f;

/** How far a line goes straight on at a bend, as a share of the way to the next one */
static constexpr float BendShare = 0.35f;

/** The space between two boxes and a line that goes back below them */
static constexpr float BackGap = 26.0f;

/** The space between two arrows that join the same boxes */
static constexpr float ArrowSpace = 16.0f;

/** Half the width and the height of an arrow from a box to itself */
static constexpr FVector2 LoopSize = FVector2(22.0f, 44.0f);

/** The least zoom that a graph opens with, at which its text is easy to read */
static constexpr float LeastFirstZoom = 0.7f;

/** The zooms, few so that few sizes of text are needed */
static constexpr float ZoomSteps[] = {0.1f, 0.15f, 0.2f, 0.27f, 0.35f, 0.42f, 0.5f, 0.6f, 0.7f, 0.85f, 1.0f, 1.25f, 1.5f, 2.0f};

void LGraphPicturesLibrary::PlaceColumns(FGraphPicture& Picture, FVector2 Room)
{
    int32 Sides = 0;
    TMap<int32, int32> Rows;
    for (const FGraphNodeView& Node : Picture.Nodes)
    {
        Sides = LMathLibrary::Max(Sides, LMathLibrary::Abs(Node.Column));
        ++Rows.FindOrAdd(Node.Column);
    }
    const float Step = LMathLibrary::Max(Room.X / static_cast<float>(Sides * 2 + 1), NodeSize.X + LeastGap);
    for (FGraphNodeView& Node : Picture.Nodes)
    {
        const float Height = LMathLibrary::Min(RowHeight * static_cast<float>(Rows.FindChecked(Node.Column)), Room.Y);
        Node.Place = FVector2(static_cast<float>(Node.Column) * Step, (static_cast<float>(Node.Row) + 0.5f) * RowHeight - Height * 0.5f);
    }
}

void LGraphPicturesLibrary::GetBounds(const FGraphPicture& Picture, FVector2& OutMin, FVector2& OutMax)
{
    TArray<FVector2> Corners;
    for (const FGraphNodeView& Node : Picture.Nodes)
    {
        Corners.Add(Node.Place - Node.Size * 0.5f);
        Corners.Add(Node.Place + Node.Size * 0.5f);
    }
    for (const FGraphCommentView& Comment : Picture.Comments)
    {
        Corners.Add(Comment.Place);
        Corners.Add(Comment.Place + Comment.Size);
    }
    OutMin = Corners.IsEmpty() ? FVector2() : Corners[0];
    OutMax = OutMin;
    for (const FVector2& Corner : Corners)
    {
        OutMin = FVector2(LMathLibrary::Min(OutMin.X, Corner.X), LMathLibrary::Min(OutMin.Y, Corner.Y));
        OutMax = FVector2(LMathLibrary::Max(OutMax.X, Corner.X), LMathLibrary::Max(OutMax.Y, Corner.Y));
    }
}

int32 LGraphPicturesLibrary::FindAt(const FGraphPicture& Picture, FVector2 Point)
{
    // The last box lies on top
    for (int32 Index = Picture.Nodes.Num() - 1; Index >= 0; --Index)
    {
        const FVector2 Offset = Point - Picture.Nodes[Index].Place;
        const FVector2 Half = Picture.Nodes[Index].Size * 0.5f;
        if (LMathLibrary::Abs(Offset.X) <= Half.X && LMathLibrary::Abs(Offset.Y) <= Half.Y)
        {
            return Index;
        }
    }
    return IndexNone;
}

int32 LGraphPicturesLibrary::FindNode(const FGraphPicture& Picture, FStringView Id)
{
    return Picture.Nodes.IndexOfByPredicate([Id](const FGraphNodeView& Node)
    {
        return Node.Id == Id;
    });
}

bool LGraphPicturesLibrary::Matches(const FGraphNodeView& Node, FStringView Search)
{
    return LTextSearchLibrary::Matches(Search, {Node.Title, Node.Detail, Node.Tooltip, Node.Note});
}

int32 LGraphPicturesLibrary::FindText(const FGraphPicture& Picture, FStringView Search, int32 After)
{
    for (int32 Step = 1; Step <= Picture.Nodes.Num() && !Search.IsEmpty(); ++Step)
    {
        const int32 Index = (After + Step) % Picture.Nodes.Num();
        if (Matches(Picture.Nodes[Index], Search))
        {
            return Index;
        }
    }
    return IndexNone;
}

TArray<FVector2> LGraphPicturesLibrary::MakeLine(FVector2 From, FVector2 To, float Swing)
{
    // A line that goes back takes a wide turn at both ends, so that it shows beside the boxes
    const float Turn = LMathLibrary::Max(From.X - To.X, 0.0f) * 0.5f;
    const float Pull = LMathLibrary::Max((To.X - From.X) * 0.5f, LMathLibrary::Min((To - From).Length() * 0.5f, Swing) + Turn);
    TArray<FVector2> Points = {From};
    AddCurve(Points, From, From + FVector2(Pull, 0.0f), To - FVector2(Pull, 0.0f), To);
    return Points;
}

void LGraphPicturesLibrary::AddCurve(TArray<FVector2>& Points, FVector2 From, FVector2 Out, FVector2 In, FVector2 To)
{
    // The way through Out and In is longer than the curve, so a curve that turns back gets enough parts too
    const float Way = (Out - From).Length() + (In - Out).Length() + (To - In).Length();
    const int32 Parts = static_cast<int32>(LMathLibrary::Clamp(Way / PartLength, LeastParts, MostParts));
    Points.Reserve(Points.Num() + Parts);
    for (int32 Index = 1; Index <= Parts; ++Index)
    {
        const float Alpha = static_cast<float>(Index) / static_cast<float>(Parts);
        const float Rest = 1.0f - Alpha;
        Points.Add(From * (Rest * Rest * Rest) + Out * (3.0f * Rest * Rest * Alpha) + In * (3.0f * Rest * Alpha * Alpha) + To * (Alpha * Alpha * Alpha));
    }
}

TArray<FVector2> LGraphPicturesLibrary::MakeArrow(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    const FGraphNodeView& From = Picture.Nodes[Link.From];
    const FGraphNodeView& To = Picture.Nodes[Link.To];
    if (Link.From == Link.To && Link.Bends.IsEmpty())
    {
        const FVector2 Top = From.Place - FVector2(0.0f, From.Size.Y * 0.5f);
        const FVector2 Half = FVector2(LoopSize.X * 0.5f, 0.0f);
        TArray<FVector2> Points = {Top - Half};
        AddCurve(Points, Top - Half, Top - LoopSize, Top + FVector2(LoopSize.X, -LoopSize.Y), Top + Half);
        return Points;
    }
    const FVector2 Shift = GetArrowShift(Picture, Link);
    TArray<FVector2> Stops = {From.Place + Shift};
    Stops.Append(Link.Bends);
    Stops.Add(To.Place + Shift);
    const FVector2 Start = FindEdge(From, Stops[0], Stops[1]);
    const FVector2 End = FindEdge(To, Stops.Last(), Stops[Stops.Num() - 2]);
    Stops[0] = Start;
    Stops.Last() = End;
    return Stops;
}

FVector2 LGraphPicturesLibrary::GetLabelPlace(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    // In the middle of the longest stretch
    const TArray<FVector2> Points = MakeArrow(Picture, Link);
    FVector2 Middle = Points[0];
    float Longest = -1.0f;
    for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
    {
        if (const float Length = (Points[Index + 1] - Points[Index]).Length(); Length > Longest + 0.01f)
        {
            Longest = Length;
            Middle = (Points[Index] + Points[Index + 1]) * 0.5f;
        }
    }
    if (Link.From == Link.To && Link.Bends.IsEmpty())
    {
        return Points[Points.Num() / 2] - FVector2(0.0f, Link.LabelSize.Y * 0.5f);
    }

    // Two arrows beside each other have their texts on the outer sides
    const FVector2 Shift = GetArrowShift(Picture, Link);
    const float Way = Shift.Length();
    if (Way < 0.01f)
    {
        return Middle;
    }
    const FVector2 Out = Shift * (1.0f / Way);
    return Middle + Out * (LMathLibrary::Abs(Out.X) * Link.LabelSize.X * 0.5f + LMathLibrary::Abs(Out.Y) * Link.LabelSize.Y * 0.5f + 1.0f);
}

FVector2 LGraphPicturesLibrary::GetArrowShift(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    int32 Count = 0;
    int32 Own = 0;
    for (const FGraphLinkView& Other : Picture.Links)
    {
        const bool bSame = (Other.From == Link.From && Other.To == Link.To) || (Other.From == Link.To && Other.To == Link.From);
        if (bSame && Other.bArrow && Other.Bends.IsEmpty())
        {
            Own = Other.Id == Link.Id ? Count : Own;
            ++Count;
        }
    }
    if (Count < 2 || !Link.Bends.IsEmpty())
    {
        return FVector2();
    }

    // Seen the same way for both directions, so that they do not change sides
    const FVector2 Way = Picture.Nodes[LMathLibrary::Max(Link.From, Link.To)].Place - Picture.Nodes[LMathLibrary::Min(Link.From, Link.To)].Place;
    const float Length = Way.Length();
    return Length < 0.01f ? FVector2() : FVector2(-Way.Y, Way.X) * ((static_cast<float>(Own) - static_cast<float>(Count - 1) * 0.5f) * ArrowSpace / Length);
}

FVector2 LGraphPicturesLibrary::FindEdge(const FGraphNodeView& Node, FVector2 Start, FVector2 Toward)
{
    const FVector2 Half = Node.Size * 0.5f;
    const FVector2 Offset = Start - Node.Place;
    const FVector2 Way = Toward - Start;
    const auto GetShare = [](float From, float Step, float Side)
    {
        return Step == 0.0f ? LMathLibrary::MaxFloat : LMathLibrary::Max((Step > 0.0f ? Side - From : -Side - From) / Step, 0.0f);
    };
    const float Share = LMathLibrary::Min(GetShare(Offset.X, Way.X, Half.X), GetShare(Offset.Y, Way.Y, Half.Y));
    return Share == LMathLibrary::MaxFloat ? Start : Start + Way * Share;
}

int32 LGraphPicturesLibrary::FindEdgeAt(const FGraphPicture& Picture, FVector2 Point)
{
    const int32 Index = FindAt(Picture, Point);
    if (Index == IndexNone || !Picture.Nodes[Index].bArrows)
    {
        return IndexNone;
    }
    const FVector2 Offset = Point - Picture.Nodes[Index].Place;
    const FVector2 Inner = Picture.Nodes[Index].Size * 0.5f - FVector2(EdgeSize, EdgeSize);
    return LMathLibrary::Abs(Offset.X) > Inner.X || LMathLibrary::Abs(Offset.Y) > Inner.Y ? Index : IndexNone;
}

TArray<FVector2> LGraphPicturesLibrary::MakeLine(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    if (Link.bArrow)
    {
        return MakeArrow(Picture, Link);
    }
    const TArray<FVector2> Stops = GetStops(Picture, Link);
    if (Stops.Num() == 2)
    {
        return MakeLine(Stops[0], Stops[1], NodeSize.X * 0.5f);
    }

    // It leaves and arrives level, and passes each stop on the way from the one before to the one after
    const auto GetWay = [&Stops](int32 Index)
    {
        const FVector2 Way = Index == 0 || Index == Stops.Num() - 1 ? FVector2(1.0f, 0.0f) : Stops[Index + 1] - Stops[Index - 1];
        return Way * (1.0f / LMathLibrary::Max(Way.Length(), 1.0f));
    };
    TArray<FVector2> Points = {Stops[0]};
    for (int32 Index = 0; Index + 1 < Stops.Num(); ++Index)
    {
        const float Pull = (Stops[Index + 1] - Stops[Index]).Length() * BendShare;
        AddCurve(Points, Stops[Index], Stops[Index] + GetWay(Index) * Pull, Stops[Index + 1] - GetWay(Index + 1) * Pull, Stops[Index + 1]);
    }
    return Points;
}

bool LGraphPicturesLibrary::GoesBack(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    const FGraphNodeView& From = Picture.Nodes[Link.From];
    const FGraphNodeView& To = Picture.Nodes[Link.To];
    const float Room = (From.Size.Y + To.Size.Y) * 0.5f;
    return Link.Bends.IsEmpty() && GetLinkPlace(To, Link.In, true).X < GetLinkPlace(From, Link.Out, false).X && LMathLibrary::Abs(To.Place.Y - From.Place.Y) < Room;
}

TArray<FVector2> LGraphPicturesLibrary::GetStops(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    const FGraphNodeView& From = Picture.Nodes[Link.From];
    const FGraphNodeView& To = Picture.Nodes[Link.To];
    const FVector2 Start = GetLinkPlace(From, Link.Out, false);
    const FVector2 End = GetLinkPlace(To, Link.In, true);
    TArray<FVector2> Stops = {Start};
    Stops.Append(Link.Bends);
    if (GoesBack(Picture, Link))
    {
        // Below both boxes, and below those between them that are in its way
        float Low = LMathLibrary::Max(From.Place.Y + From.Size.Y * 0.5f, To.Place.Y + To.Size.Y * 0.5f) + BackGap;
        const auto IsInWay = [&Low, &Start, &End](const FGraphNodeView& Node)
        {
            const FVector2 Half = Node.Size * 0.5f;
            return Node.Place.X - Half.X < Start.X && Node.Place.X + Half.X > End.X && LMathLibrary::Abs(Low - Node.Place.Y) < Half.Y + BackGap * 0.5f;
        };
        while (const FGraphNodeView* const Node = Picture.Nodes.FindByPredicate(IsInWay))
        {
            Low = Node->Place.Y + Node->Size.Y * 0.5f + BackGap;
        }
        Stops.Add(FVector2(Start.X, Low));
        Stops.Add(FVector2(End.X, Low));
    }
    Stops.Add(End);
    return Stops;
}

FVector2 LGraphPicturesLibrary::GetPinPlace(const FGraphNodeView& Node, int32 Pin, bool bInput)
{
    return Node.Pins.IsValidIndex(Pin) ? Node.Place - Node.Size * 0.5f + Node.Pins[Pin].Offset
                                       : Node.Place + FVector2(bInput ? -Node.Size.X * 0.5f : Node.Size.X * 0.5f, 0.0f);
}

FVector2 LGraphPicturesLibrary::GetLinkPlace(const FGraphNodeView& Node, int32 Pin, bool bInput)
{
    const float Half = Node.Size.X * 0.5f;
    return FVector2(Node.Place.X + (bInput ? -Half : Half), GetPinPlace(Node, Pin, bInput).Y);
}

int32 LGraphPicturesLibrary::FindMarkAt(const FGraphPicture& Picture, FVector2 Point)
{
    const int32 Node = FindAt(Picture, Point);
    if (Node == IndexNone || !Picture.Nodes[Node].bUnfolds)
    {
        return IndexNone;
    }
    const FGraphNodeView& Under = Picture.Nodes[Node];
    const FVector2 Offset = FVector2(Under.Place.X + Under.Size.X * 0.5f - Point.X, Point.Y - Under.Place.Y + Under.Size.Y * 0.5f);
    return Offset.X <= MarkSize && Offset.Y <= MarkSize ? Node : IndexNone;
}

int32 LGraphPicturesLibrary::FindPinAt(const FGraphPicture& Picture, FVector2 Point, float Reach, int32& OutNode)
{
    for (int32 Index = Picture.Nodes.Num() - 1; Index >= 0; --Index)
    {
        const FGraphNodeView& Node = Picture.Nodes[Index];
        for (int32 Pin = 0; Pin < Node.Pins.Num(); ++Pin)
        {
            if (Node.Pins[Pin].bLinks && (GetPinPlace(Node, Pin, false) - Point).Length() <= Reach)
            {
                OutNode = Index;
                return Pin;
            }
        }
    }
    OutNode = IndexNone;
    return IndexNone;
}

int32 LGraphPicturesLibrary::FindLinkAt(const FGraphPicture& Picture, FVector2 Point, float Reach)
{
    // The text of an arrow is a part of it
    for (int32 Index = Picture.Links.Num() - 1; Index >= 0; --Index)
    {
        const FGraphLinkView& Link = Picture.Links[Index];
        const FVector2 Offset = Link.bArrow && !Link.Label.IsEmpty() ? Point - GetLabelPlace(Picture, Link) : FVector2();
        if (Link.bArrow && !Link.Label.IsEmpty() && LMathLibrary::Abs(Offset.X) <= Link.LabelSize.X * 0.5f && LMathLibrary::Abs(Offset.Y) <= Link.LabelSize.Y * 0.5f)
        {
            return Index;
        }
    }
    for (int32 Index = Picture.Links.Num() - 1; Index >= 0; --Index)
    {
        if (GetDistance(MakeLine(Picture, Picture.Links[Index]), Point) <= Reach)
        {
            return Index;
        }
    }
    return IndexNone;
}

float LGraphPicturesLibrary::GetDistance(const TArray<FVector2>& Points, FVector2 Point)
{
    float Least = LMathLibrary::MaxFloat;
    for (int32 Part = 0; Part + 1 < Points.Num(); ++Part)
    {
        const FVector2 Way = Points[Part + 1] - Points[Part];
        const FVector2 ToPoint = Point - Points[Part];
        const float Length = Way.X * Way.X + Way.Y * Way.Y;
        const float Share = Length > 0.0f ? LMathLibrary::Clamp((ToPoint.X * Way.X + ToPoint.Y * Way.Y) / Length, 0.0f, 1.0f) : 0.0f;
        Least = LMathLibrary::Min(Least, (ToPoint - Way * Share).Length());
    }
    return Least;
}

int32 LGraphPicturesLibrary::FindCommentAt(const FGraphPicture& Picture, FVector2 Point)
{
    for (int32 Index = Picture.Comments.Num() - 1; Index >= 0; --Index)
    {
        const FVector2 Offset = Point - Picture.Comments[Index].Place;
        if (Offset.X >= 0.0f && Offset.Y >= 0.0f && Offset.X <= Picture.Comments[Index].Size.X && Offset.Y <= CommentTitle)
        {
            return Index;
        }
    }
    return IndexNone;
}

TArray<FString> LGraphPicturesLibrary::FindInside(const FGraphPicture& Picture, FVector2 A, FVector2 B)
{
    const FVector2 Min = FVector2(LMathLibrary::Min(A.X, B.X), LMathLibrary::Min(A.Y, B.Y));
    const FVector2 Max = FVector2(LMathLibrary::Max(A.X, B.X), LMathLibrary::Max(A.Y, B.Y));
    TArray<FString> Found;
    for (const FGraphNodeView& Node : Picture.Nodes)
    {
        const FVector2 Start = Node.Place - Node.Size * 0.5f;
        const FVector2 End = Node.Place + Node.Size * 0.5f;
        if (Start.X <= Max.X && Start.Y <= Max.Y && End.X >= Min.X && End.Y >= Min.Y)
        {
            Found.Add(Node.Id);
        }
    }
    for (const FGraphCommentView& Comment : Picture.Comments)
    {
        const FVector2 End = Comment.Place + Comment.Size;
        if (Comment.Place.X >= Min.X && Comment.Place.Y >= Min.Y && End.X <= Max.X && End.Y <= Max.Y)
        {
            Found.Add(Comment.Id);
        }
    }
    return Found;
}

TArray<FString> LGraphPicturesLibrary::FindWithin(const FGraphPicture& Picture, FVector2 Min, FVector2 Max)
{
    TArray<FString> Found;
    const auto AddWithin = [&Found, Min, Max](const FString& Id, FVector2 Start, FVector2 Size)
    {
        const FVector2 End = Start + Size;
        const bool bFills = Start == Min && End == Max;
        if (!bFills && Start.X >= Min.X && Start.Y >= Min.Y && End.X <= Max.X && End.Y <= Max.Y)
        {
            Found.Add(Id);
        }
    };
    for (const FGraphNodeView& Node : Picture.Nodes)
    {
        AddWithin(Node.Id, Node.Place - Node.Size * 0.5f, Node.Size);
    }
    for (const FGraphCommentView& Comment : Picture.Comments)
    {
        AddWithin(Comment.Id, Comment.Place, Comment.Size);
    }
    return Found;
}

int32 LGraphPicturesLibrary::FindBendPlace(const FGraphPicture& Picture, const FGraphLinkView& Link, FVector2 Point)
{
    // The stretch that the point lies nearest to
    TArray<FVector2> Stops = {Link.bArrow ? Picture.Nodes[Link.From].Place : GetLinkPlace(Picture.Nodes[Link.From], Link.Out, false)};
    Stops.Append(Link.Bends);
    Stops.Add(Link.bArrow ? Picture.Nodes[Link.To].Place : GetLinkPlace(Picture.Nodes[Link.To], Link.In, true));
    int32 Best = 0;
    float Least = LMathLibrary::MaxFloat;
    for (int32 Index = 0; Index + 1 < Stops.Num(); ++Index)
    {
        const TArray<FVector2> Points = Link.bArrow ? TArray<FVector2>({Stops[Index], Stops[Index + 1]}) : MakeLine(Stops[Index], Stops[Index + 1], NodeSize.X * 0.5f);
        if (const float Distance = GetDistance(Points, Point); Distance < Least)
        {
            Least = Distance;
            Best = Index;
        }
    }
    return Best;
}

float LGraphPicturesLibrary::StepZoom(float Zoom, bool bLarger)
{
    static constexpr float Same = 0.001f;
    float Found = Zoom;
    if (bLarger)
    {
        for (const float Step : ZoomSteps)
        {
            if (Step > Zoom + Same)
            {
                return Step;
            }
        }
        return Found;
    }
    for (const float Step : ZoomSteps)
    {
        Found = Step < Zoom - Same ? Step : Found;
    }
    return Found;
}

float LGraphPicturesLibrary::FindFirstView(const FGraphPicture& Picture, FVector2 Room, FVector2& OutCenter)
{
    FVector2 Min;
    FVector2 Max;
    GetBounds(Picture, Min, Max);
    OutCenter = (Min + Max) * 0.5f;
    const float Fit = FitZoom(Max - Min, Room);
    if (Fit >= LeastFirstZoom || Picture.Nodes.IsEmpty())
    {
        return Fit;
    }

    // The first box stands at the left, in the middle of the height as far as the graph goes
    const FVector2 Half = Room * (0.5f / LeastFirstZoom);
    const FGraphNodeView* First = &Picture.Nodes[0];
    for (const FGraphNodeView& Node : Picture.Nodes)
    {
        First = Node.Place.X - Node.Size.X * 0.5f < First->Place.X - First->Size.X * 0.5f ? &Node : First;
    }
    OutCenter.X = Max.X - Min.X > Half.X * 2.0f ? Min.X + Half.X : OutCenter.X;
    OutCenter.Y = Max.Y - Min.Y > Half.Y * 2.0f ? LMathLibrary::Clamp(First->Place.Y, Min.Y + Half.Y, Max.Y - Half.Y) : OutCenter.Y;
    return LeastFirstZoom;
}

float LGraphPicturesLibrary::FitZoom(FVector2 Size, FVector2 Room)
{
    float Fit = ZoomSteps[0];
    for (const float Step : ZoomSteps)
    {
        Fit = Step <= 1.0f && Size.X * Step <= Room.X && Size.Y * Step <= Room.Y ? Step : Fit;
    }
    return Fit;
}
