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
    OutMin = FVector2();
    OutMax = FVector2();
    for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
    {
        const FVector2 Min = Picture.Nodes[Index].Place - NodeSize * 0.5f;
        const FVector2 Max = Picture.Nodes[Index].Place + NodeSize * 0.5f;
        OutMin = Index == 0 ? Min : FVector2(FMath::Min(OutMin.X, Min.X), FMath::Min(OutMin.Y, Min.Y));
        OutMax = Index == 0 ? Max : FVector2(FMath::Max(OutMax.X, Max.X), FMath::Max(OutMax.Y, Max.Y));
    }
}

int32 FGraphPictures::FindAt(const FGraphPicture& Picture, FVector2 Point)
{
    // The last box lies on top
    for (int32 Index = Picture.Nodes.Num() - 1; Index >= 0; --Index)
    {
        const FVector2 Offset = Point - Picture.Nodes[Index].Place;
        if (FMath::Abs(Offset.X) <= NodeSize.X * 0.5f && FMath::Abs(Offset.Y) <= NodeSize.Y * 0.5f)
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
    return FTextSearch::Matches(Search, {Node.Title, Node.Detail, Node.Tooltip});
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
    const float Pull = FMath::Max((To.X - From.X) * 0.5f, FMath::Min((To - From).Length() * 0.5f, Swing));
    const FVector2 Out = From + FVector2(Pull, 0.0f);
    const FVector2 In = To - FVector2(Pull, 0.0f);
    const int32 Parts = static_cast<int32>(FMath::Clamp((To - From).Length() / PartLength, LeastParts, MostParts));
    TArray<FVector2> Points;
    Points.Reserve(Parts + 1);
    for (int32 Index = 0; Index <= Parts; ++Index)
    {
        const float Alpha = static_cast<float>(Index) / static_cast<float>(Parts);
        const float Rest = 1.0f - Alpha;
        Points.Add(From * (Rest * Rest * Rest) + Out * (3.0f * Rest * Rest * Alpha) + In * (3.0f * Rest * Alpha * Alpha) + To * (Alpha * Alpha * Alpha));
    }
    return Points;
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
