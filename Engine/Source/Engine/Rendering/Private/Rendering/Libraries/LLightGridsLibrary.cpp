#include "Rendering/Libraries/LLightGridsLibrary.h"

#include "Rendering/Libraries/LLightCullingLibrary.h"

// About how many cells a light reaches, to make room for them at once
static constexpr int32 UsualCells = 64;

// With perspective, the first slice ends no nearer than this, in centimeters, so the rest are not spent up close
static constexpr float NearestSlice = 50.0f;

FLightGrid LLightGridsLibrary::Build(
    TArrayView<const FDrawLight> Lights, const FMatrix44& ViewProjection, const FVector& Forward, bool bPerspective)
{
    ENGINE_TRACE_SCOPE("Render.LightGrid");
    FLightGrid Grid;
    Grid.ViewProjection = ViewProjection;
    Grid.Forward = Forward;
    Grid.bPerspective = bPerspective;
    if (Lights.IsEmpty())
    {
        return Grid;
    }
    FitSlices(Grid, Lights);
    Grid.Cells.SetNum(FLightGrid::CellCount);
    const FCellPlanes Planes = GetPlanes(Grid);
    TArray<FEntry> Entries;
    Entries.Reserve(Lights.Num() * UsualCells);
    for (int32 Index = 0; Index < Lights.Num(); ++Index)
    {
        AddLight(Grid, Planes, Lights[Index], Index, Entries);
    }

    // The counts give each cell its run. The entries came light by light, so each run keeps the lights' order
    uint32 First = 0;
    for (FLightGridCell& Cell : Grid.Cells)
    {
        Cell.First = First;
        First += Cell.Count;
        Grid.MostInCell = LMathLibrary::Max(Grid.MostInCell, static_cast<int32>(Cell.Count));
        Cell.Count = 0;
    }
    Grid.Lights.SetNum(Entries.Num());
    for (const FEntry& Entry : Entries)
    {
        FLightGridCell& Cell = Grid.Cells[static_cast<int32>(Entry.Cell)];
        Grid.Lights[static_cast<int32>(Cell.First + Cell.Count++)] = Entry.Light;
    }
    return Grid;
}

int32 LLightGridsLibrary::FindCell(const FLightGrid& Grid, const FVector& Position)
{
    if (Grid.Cells.IsEmpty())
    {
        return IndexNone;
    }
    const float Slice = GetSlice(Grid, FVector::DotProduct(Position, Grid.Forward));
    if (Slice < Grid.LowestSlice || Slice >= static_cast<float>(FLightGrid::Slices))
    {
        return IndexNone;
    }
    const FVector Clip = Grid.ViewProjection.TransformPoint(Position);
    const auto GetPlace = [](float Clipped, int32 Count)
    {
        const float Place = (Clipped * 0.5f + 0.5f) * static_cast<float>(Count);
        return static_cast<int32>(LMathLibrary::Clamp(Place, 0.0f, static_cast<float>(Count - 1)));
    };
    const int32 Column = GetPlace(Clip.X, FLightGrid::Columns);
    const int32 Row = GetPlace(Clip.Y, FLightGrid::Rows);
    return (static_cast<int32>(LMathLibrary::Max(Slice, 0.0f)) * FLightGrid::Rows + Row) * FLightGrid::Columns + Column;
}

void LLightGridsLibrary::FitSlices(FLightGrid& Grid, TArrayView<const FDrawLight> Lights)
{
    const FPlane Eye = FPlane(Grid.Forward, 0.0f);
    float Near = LMathLibrary::MaxFloat;
    float Far = -LMathLibrary::MaxFloat;
    for (const FDrawLight& Light : Lights)
    {
        const FVector2 Depths = GetReach(Light, Eye, GetMargin(Light));
        Near = LMathLibrary::Min(Near, Depths.X);
        Far = LMathLibrary::Max(Far, Depths.Y);
    }
    if (Grid.bPerspective)
    {
        // Each slice is a fixed times deeper than the one before, so cells stay about as deep as they are wide
        Grid.LowestSlice = Near < NearestSlice ? -LMathLibrary::MaxFloat : 0.0f;
        Near = LMathLibrary::Max(Near, NearestSlice);
        Far = LMathLibrary::Max(Far, Near * 2.0f);
        Grid.SliceScale = static_cast<float>(FLightGrid::Slices) / (LMathLibrary::Log2(Far) - LMathLibrary::Log2(Near));
        Grid.SliceOffset = -LMathLibrary::Log2(Near) * Grid.SliceScale;
        return;
    }
    Far = LMathLibrary::Max(Far, Near + 1.0f);
    Grid.SliceScale = static_cast<float>(FLightGrid::Slices) / (Far - Near);
    Grid.SliceOffset = -Near * Grid.SliceScale;
}

float LLightGridsLibrary::GetSlice(const FLightGrid& Grid, float Depth)
{
    static constexpr float SmallestDepth = 1.0e-4f;
    const float Along = Grid.bPerspective ? LMathLibrary::Log2(LMathLibrary::Max(Depth, SmallestDepth)) : Depth;
    return Along * Grid.SliceScale + Grid.SliceOffset;
}

float LLightGridsLibrary::GetSliceStart(const FLightGrid& Grid, int32 Slice)
{
    const float Along = (static_cast<float>(Slice) - Grid.SliceOffset) / Grid.SliceScale;
    return Grid.bPerspective ? LMathLibrary::Exp2(Along) : Along;
}

LLightGridsLibrary::FCellPlanes LLightGridsLibrary::GetPlanes(const FLightGrid& Grid)
{
    // The points at clip place P lie where row X minus P times row W is 0
    const FMatrix44& Matrix = Grid.ViewProjection;
    const auto GetPlane = [&Matrix](int32 Row, int32 Index, int32 Count)
    {
        const float Place = -1.0f + 2.0f * static_cast<float>(Index) / static_cast<float>(Count);
        float Values[4];
        for (int32 Column = 0; Column < 4; ++Column)
        {
            Values[Column] = Matrix.M[Column][Row] - Place * Matrix.M[Column][3];
        }
        const FVector Normal = FVector(Values[0], Values[1], Values[2]);
        const float Length = LMathLibrary::Max(Normal.Length(), 1.0e-20f);
        return FPlane(Normal / Length, Values[3] / Length);
    };
    FCellPlanes Planes;
    for (int32 Index = 0; Index <= FLightGrid::Columns; ++Index)
    {
        Planes.Columns[Index] = GetPlane(0, Index, FLightGrid::Columns);
    }
    for (int32 Index = 0; Index <= FLightGrid::Rows; ++Index)
    {
        Planes.Rows[Index] = GetPlane(1, Index, FLightGrid::Rows);
    }
    for (int32 Index = 0; Index <= FLightGrid::Slices; ++Index)
    {
        // The first slice starts at the eye when lights reach nearer than it
        const bool bFromEye = Index == 0 && Grid.LowestSlice < 0.0f;
        Planes.Slices[Index] = FPlane(Grid.Forward, bFromEye ? 0.0f : -GetSliceStart(Grid, Index));
    }
    return Planes;
}

float LLightGridsLibrary::GetMargin(const FDrawLight& Light)
{
    return 0.01f + (Light.Range + Light.Position.Length()) * 1.0e-4f;
}

FVector2 LLightGridsLibrary::GetReach(const FDrawLight& Light, const FPlane& Plane, float Margin)
{
    const float Apex = Plane.GetDistance(Light.Position);
    if (Light.CosOuter < -1.0f)
    {
        return FVector2(Apex - Light.Range - Margin, Apex + Light.Range + Margin);
    }

    // A cone reaches toward a direction with the ray of it that leans that way most
    const float CosOuter = LMathLibrary::Clamp(Light.CosOuter, 0.0f, 1.0f);
    const float SinOuter = LMathLibrary::Sqrt(1.0f - CosOuter * CosOuter);
    const float Along = LMathLibrary::Clamp(FVector::DotProduct(Plane.Normal, Light.Direction), -1.0f, 1.0f);
    const float Across = LMathLibrary::Sqrt(1.0f - Along * Along);
    const auto GetToward = [CosOuter, SinOuter, Across](float Cosine)
    {
        return Cosine >= CosOuter ? 1.0f : LMathLibrary::Max(Cosine * CosOuter + Across * SinOuter, 0.0f);
    };
    return FVector2(Apex - Light.Range * GetToward(-Along) - Margin, Apex + Light.Range * GetToward(Along) + Margin);
}

LLightGridsLibrary::FSpan LLightGridsLibrary::GetSpan(const FDrawLight& Light, TArrayView<const FPlane> Planes)
{
    // A cell lies on the high side of its first plane and on the low side of the next
    FSpan Span;
    bool bFound = false;
    const float Margin = GetMargin(Light);
    FVector2 Reach = GetReach(Light, Planes[0], Margin);
    for (int32 Index = 0; Index + 1 < Planes.Num(); ++Index)
    {
        const FVector2 Next = GetReach(Light, Planes[Index + 1], Margin);
        if (Reach.Y > 0.0f && Next.X < 0.0f)
        {
            Span.First = bFound ? Span.First : Index;
            Span.Last = Index;
            bFound = true;
        }
        Reach = Next;
    }
    return Span;
}

bool LLightGridsLibrary::ClipBall(const FPlane& Low, const FPlane& High, FVector& Center, float& Radius2)
{
    const float BelowLow = -Low.GetDistance(Center);
    const float PastHigh = High.GetDistance(Center);
    if (BelowLow <= 0.0f && PastHigh <= 0.0f)
    {
        return true;
    }

    // Past a plane, what is left of a ball lies in a smaller one around its center moved onto the plane
    const bool bLow = BelowLow > 0.0f;
    const float Outside = bLow ? BelowLow : PastHigh;
    Radius2 -= Outside * Outside;
    Center += bLow ? Low.Normal * Outside : High.Normal * -Outside;
    return Radius2 > 0.0f;
}

void LLightGridsLibrary::AddLight(
    FLightGrid& Grid, const FCellPlanes& Planes, const FDrawLight& Light, int32 Index, TArray<FEntry>& Entries)
{
    const FSpan Columns = GetSpan(Light, Planes.Columns);
    const FSpan Rows = GetSpan(Light, Planes.Rows);
    const FVector2 Depths = GetReach(Light, FPlane(Grid.Forward, 0.0f), GetMargin(Light));
    if (Columns.Last < Columns.First || Rows.Last < Rows.First || (Grid.bPerspective && Depths.Y <= 0.0f))
    {
        return;
    }
    static constexpr float LastSlice = static_cast<float>(FLightGrid::Slices - 1);
    const int32 FirstSlice = static_cast<int32>(LMathLibrary::Clamp(GetSlice(Grid, Depths.X), 0.0f, LastSlice));
    const int32 LightLastSlice = static_cast<int32>(LMathLibrary::Clamp(GetSlice(Grid, Depths.Y), 0.0f, LastSlice));

    // The ball around the light's reach, cut down to each slice, then to each row, then tested by column
    const TStaticArray<float, 4> Bounds = LLightCullingLibrary::GetBounds(Light);
    const FVector Middle = FVector(Bounds[0], Bounds[1], Bounds[2]);
    const float Radius = Bounds[3] + GetMargin(Light);
    for (int32 Slice = FirstSlice; Slice <= LightLastSlice; ++Slice)
    {
        FVector SliceCenter = Middle;
        float SliceRadius2 = Radius * Radius;
        if (!ClipBall(Planes.Slices[Slice], Planes.Slices[Slice + 1], SliceCenter, SliceRadius2))
        {
            continue;
        }
        for (int32 Row = Rows.First; Row <= Rows.Last; ++Row)
        {
            FVector Center = SliceCenter;
            float Radius2 = SliceRadius2;
            if (!ClipBall(Planes.Rows[Row], Planes.Rows[Row + 1], Center, Radius2))
            {
                continue;
            }
            const float Reach = LMathLibrary::Sqrt(Radius2);
            float Distance = Planes.Columns[Columns.First].GetDistance(Center);
            for (int32 Column = Columns.First; Column <= Columns.Last; ++Column)
            {
                const float Next = Planes.Columns[Column + 1].GetDistance(Center);
                if (Distance > -Reach && Next < Reach)
                {
                    AddToCell(Grid, (Slice * FLightGrid::Rows + Row) * FLightGrid::Columns + Column, Index, Entries);
                }
                Distance = Next;
            }
        }
    }
}

void LLightGridsLibrary::AddToCell(FLightGrid& Grid, int32 Cell, int32 Index, TArray<FEntry>& Entries)
{
    // First counts the lights left out until Build gives the cell its run, so a full cell counts once
    FLightGridCell& Added = Grid.Cells[Cell];
    if (Added.Count >= static_cast<uint32>(FLightGrid::MaxCellLights))
    {
        Grid.FullCells += Added.First == 0 ? 1 : 0;
        ++Added.First;
        return;
    }
    ++Added.Count;
    FEntry Entry;
    Entry.Cell = static_cast<uint32>(Cell);
    Entry.Light = static_cast<uint32>(Index);
    Entries.Add(Entry);
}
