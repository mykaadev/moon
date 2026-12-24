#include "Graphs/Library/FGraphPictures.h"

#include "Strings/Library/FTextSearch.h"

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

/** The zooms, few so that few sizes of text are needed */
static constexpr float ZoomSteps[] = {0.1f, 0.15f, 0.2f, 0.27f, 0.35f, 0.42f, 0.5f, 0.6f, 0.7f, 0.85f, 1.0f, 1.25f, 1.5f, 2.0f};

void FGraphPictures::PlaceColumns(FGraphPicture& Picture, FVector2 Room)
{
    int32 Sides = 0;
    TMap<int32, int32> Rows;
    for (const FGraphNodeView& Node : Picture.Nodes)
    {
        Sides = FMath::Max(Sides, FMath::Abs(Node.Column));
        ++Rows.FindOrAdd(Node.Column);
    }
    const float Step = FMath::Max(Room.X / static_cast<float>(Sides * 2 + 1), NodeSize.X + LeastGap);
    for (FGraphNodeView& Node : Picture.Nodes)
    {
        const float Height = FMath::Min(RowHeight * static_cast<float>(Rows.FindChecked(Node.Column)), Room.Y);
        Node.Place = FVector2(static_cast<float>(Node.Column) * Step, (static_cast<float>(Node.Row) + 0.5f) * RowHeight - Height * 0.5f);
    }
}

void FGraphPictures::GetBounds(const FGraphPicture& Picture, FVector2& OutMin, FVector2& OutMax)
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
        OutMin = FVector2(FMath::Min(OutMin.X, Corner.X), FMath::Min(OutMin.Y, Corner.Y));
        OutMax = FVector2(FMath::Max(OutMax.X, Corner.X), FMath::Max(OutMax.Y, Corner.Y));
    }
}

int32 FGraphPictures::FindAt(const FGraphPicture& Picture, FVector2 Point)
{
    // The last box lies on top
    for (int32 Index = Picture.Nodes.Num() - 1; Index >= 0; --Index)
    {
        const FVector2 Offset = Point - Picture.Nodes[Index].Place;
        const FVector2 Half = Picture.Nodes[Index].Size * 0.5f;
        if (FMath::Abs(Offset.X) <= Half.X && FMath::Abs(Offset.Y) <= Half.Y)
        {
            return Index;
        }
    }
    return IndexNone;
}

int32 FGraphPictures::FindNode(const FGraphPicture& Picture, FStringView Id)
{
    return Picture.Nodes.IndexOfByPredicate([Id](const FGraphNodeView& Node)
    {
        return Node.Id == Id;
    });
}

bool FGraphPictures::Matches(const FGraphNodeView& Node, FStringView Search)
{
    return FTextSearch::Matches(Search, {Node.Title, Node.Detail, Node.Tooltip, Node.Note});
}

int32 FGraphPictures::FindText(const FGraphPicture& Picture, FStringView Search, int32 After)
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

TArray<FVector2> FGraphPictures::MakeLine(FVector2 From, FVector2 To, float Swing)
{
    // A line that goes back takes a wide turn at both ends, so that it shows beside the boxes
    const float Turn = FMath::Max(From.X - To.X, 0.0f) * 0.5f;
    const float Pull = FMath::Max((To.X - From.X) * 0.5f, FMath::Min((To - From).Length() * 0.5f, Swing) + Turn);
    TArray<FVector2> Points = {From};
    AddCurve(Points, From, From + FVector2(Pull, 0.0f), To - FVector2(Pull, 0.0f), To);
    return Points;
}

void FGraphPictures::AddCurve(TArray<FVector2>& Points, FVector2 From, FVector2 Out, FVector2 In, FVector2 To)
{
    // The way through Out and In is longer than the curve, so a curve that turns back gets enough parts too
    const float Way = (Out - From).Length() + (In - Out).Length() + (To - In).Length();
    const int32 Parts = static_cast<int32>(FMath::Clamp(Way / PartLength, LeastParts, MostParts));
    Points.Reserve(Points.Num() + Parts);
    for (int32 Index = 1; Index <= Parts; ++Index)
    {
        const float Alpha = static_cast<float>(Index) / static_cast<float>(Parts);
        const float Rest = 1.0f - Alpha;
        Points.Add(From * (Rest * Rest * Rest) + Out * (3.0f * Rest * Rest * Alpha) + In * (3.0f * Rest * Alpha * Alpha) + To * (Alpha * Alpha * Alpha));
    }
}

TArray<FVector2> FGraphPictures::MakeLine(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    const TArray<FVector2> Stops = GetStops(Picture, Link);
    if (Stops.Num() == 2)
    {
        return MakeLine(Stops[0], Stops[1], NodeSize.X * 0.5f);
    }

    // It leaves and arrives level, and passes each stop on the way from the one before to the one after
    const auto GetWay = [&Stops](int32 Index)
    {
        const FVector2 Way = Index == 0 || Index == Stops.Num() - 1 ? FVector2(1.0f, 0.0f) : Stops[Index + 1] - Stops[Index - 1];
        return Way * (1.0f / FMath::Max(Way.Length(), 1.0f));
    };
    TArray<FVector2> Points = {Stops[0]};
    for (int32 Index = 0; Index + 1 < Stops.Num(); ++Index)
    {
        const float Pull = (Stops[Index + 1] - Stops[Index]).Length() * BendShare;
        AddCurve(Points, Stops[Index], Stops[Index] + GetWay(Index) * Pull, Stops[Index + 1] - GetWay(Index + 1) * Pull, Stops[Index + 1]);
    }
    return Points;
}

bool FGraphPictures::GoesBack(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    const FGraphNodeView& From = Picture.Nodes[Link.From];
    const FGraphNodeView& To = Picture.Nodes[Link.To];
    const float Room = (From.Size.Y + To.Size.Y) * 0.5f;
    return Link.Bends.IsEmpty() && GetLinkPlace(To, Link.In, true).X < GetLinkPlace(From, Link.Out, false).X && FMath::Abs(To.Place.Y - From.Place.Y) < Room;
}

TArray<FVector2> FGraphPictures::GetStops(const FGraphPicture& Picture, const FGraphLinkView& Link)
{
    const FGraphNodeView& From = Picture.Nodes[Link.From];
    const FGraphNodeView& To = Picture.Nodes[Link.To];
    const FVector2 Start = GetLinkPlace(From, Link.Out, false);
    const FVector2 End = GetLinkPlace(To, Link.In, true);
    TArray<FVector2> Stops = {Start};
    Stops.Append(Link.Bends);
    if (GoesBack(Picture, Link))
    {
        // Below both boxes
        const float Low = FMath::Max(From.Place.Y + From.Size.Y * 0.5f, To.Place.Y + To.Size.Y * 0.5f) + BackGap;
        Stops.Add(FVector2(Start.X, Low));
        Stops.Add(FVector2(End.X, Low));
    }
    Stops.Add(End);
    return Stops;
}

FVector2 FGraphPictures::GetPinPlace(const FGraphNodeView& Node, int32 Pin, bool bInput)
{
    return Node.Pins.IsValidIndex(Pin) ? Node.Place - Node.Size * 0.5f + Node.Pins[Pin].Offset
                                       : Node.Place + FVector2(bInput ? -Node.Size.X * 0.5f : Node.Size.X * 0.5f, 0.0f);
}

FVector2 FGraphPictures::GetLinkPlace(const FGraphNodeView& Node, int32 Pin, bool bInput)
{
    const float Half = Node.Size.X * 0.5f;
    return FVector2(Node.Place.X + (bInput ? -Half : Half), GetPinPlace(Node, Pin, bInput).Y);
}

int32 FGraphPictures::FindPinAt(const FGraphPicture& Picture, FVector2 Point, float Reach, int32& OutNode)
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

int32 FGraphPictures::FindLinkAt(const FGraphPicture& Picture, FVector2 Point, float Reach)
{
    for (int32 Index = Picture.Links.Num() - 1; Index >= 0; --Index)
    {
        const TArray<FVector2> Points = MakeLine(Picture, Picture.Links[Index]);
        for (int32 Part = 0; Part + 1 < Points.Num(); ++Part)
        {
            const FVector2 Way = Points[Part + 1] - Points[Part];
            const FVector2 ToPoint = Point - Points[Part];
            const float Length = Way.X * Way.X + Way.Y * Way.Y;
            const float Share = Length > 0.0f ? FMath::Clamp((ToPoint.X * Way.X + ToPoint.Y * Way.Y) / Length, 0.0f, 1.0f) : 0.0f;
            if ((ToPoint - Way * Share).Length() <= Reach)
            {
                return Index;
            }
        }
    }
    return IndexNone;
}

int32 FGraphPictures::FindCommentAt(const FGraphPicture& Picture, FVector2 Point)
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

TArray<FString> FGraphPictures::FindInside(const FGraphPicture& Picture, FVector2 A, FVector2 B)
{
    const FVector2 Min = FVector2(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
    const FVector2 Max = FVector2(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y));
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

TArray<FString> FGraphPictures::FindWithin(const FGraphPicture& Picture, FVector2 Min, FVector2 Max)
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

int32 FGraphPictures::FindBendPlace(const FGraphPicture& Picture, const FGraphLinkView& Link, FVector2 Point)
{
    // The stretch that the point lies nearest to
    TArray<FVector2> Stops = {GetLinkPlace(Picture.Nodes[Link.From], Link.Out, false)};
    Stops.Append(Link.Bends);
    Stops.Add(GetLinkPlace(Picture.Nodes[Link.To], Link.In, true));
    int32 Best = 0;
    float Least = 0.0f;
    for (int32 Index = 0; Index + 1 < Stops.Num(); ++Index)
    {
        for (const FVector2& Passed : MakeLine(Stops[Index], Stops[Index + 1], NodeSize.X * 0.5f))
        {
            const float Distance = (Passed - Point).Length();
            if ((Index == 0 && Best == 0 && Least == 0.0f) || Distance < Least)
            {
                Least = Distance;
                Best = Index;
            }
        }
    }
    return Best;
}

float FGraphPictures::StepZoom(float Zoom, bool bLarger)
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

float FGraphPictures::FitZoom(FVector2 Size, FVector2 Room)
{
    float Fit = ZoomSteps[0];
    for (const float Step : ZoomSteps)
    {
        Fit = Step <= 1.0f && Size.X * Step <= Room.X && Size.Y * Step <= Room.Y ? Step : Fit;
    }
    return Fit;
}
