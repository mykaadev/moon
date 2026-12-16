// The lines of a grid on a surface of any kind: how much of a pixel the lines cover, for squares of
// fixed sizes in the world. Lines stay sharp near the eye, get thinner with distance down to a least
// width, then fainter, and become one even tone before they could flicker. After Ben Golus,
// "The Best Darn Grid Shader (Yet)"
module GridPattern;

// Squares of one size
public struct FGridLevel
{
    // The side of a square and the width of its lines, in centimeters
    public float Cell;
    public float Width;

    // How strong its lines are, 0 to 1
    public float Strength;

    // How many pixels wide a square is where its lines start to show and where they show in full; 0 for always
    public float ShowFrom;
    public float ShowFull;
};

// The squares of every grid: small ones for close-ups, then 1, 10 and 100 meters
public static const FGridLevel GridLevels[4] = {
    { 10.0, 0.2, 0.25, 60.0, 150.0 },
    { 100.0, 1.0, 0.5, 0.0, 0.0 },
    { 1000.0, 2.0, 1.0, 0.0, 0.0 },
    { 10000.0, 3.0, 1.0, 0.0, 0.0 },
};

// The share of the ground that lines never cover more than, once they are at their least width: a
// line gets fainter when its square is smaller than 1 over this, in least widths
static const float GridTone = 1.0 / 16.0;

// How much a line Width wide covers a pixel Pixel wide, Distance from its middle
public float LineCover(float Distance, float Width, float Pixel)
{
    return saturate((Width * 0.5 - abs(Distance)) / Pixel + 0.5);
}

// How much the lines of Level that lie across one side of its squares cover a pixel: Place is its place
// from any corner of a square and Pixel its size, in centimeters along that side; Least is the least width
// of a line, in pixels
float LevelCover(FGridLevel Level, float Place, float Pixel, float Least)
{
    // Everything as a share of a square
    const float Size = max(Pixel / Level.Cell, 1e-6);
    const float Distance = abs(frac(Place / Level.Cell - 0.5) - 0.5);
    const float Narrowest = Size * Least;
    const float Faint = saturate(GridTone / Narrowest);
    const float Line = LineCover(Distance, max(Level.Width / Level.Cell, Narrowest), Size) * Faint;
    float Cover = lerp(Line, GridTone, smoothstep(0.25, 0.5, Size));
    if (Level.ShowFull > 0.0)
    {
        Cover *= smoothstep(Level.ShowFrom, Level.ShowFull, 1.0 / Size);
    }
    return Cover * Level.Strength;
}

// How much the lines of every level cover a pixel, 0 to 1: Place is its place from a corner of the
// largest square and Pixel its size, in centimeters along both sides; Least is the least width of a
// line, in pixels, and FlatWidth is true for lines of that width at any distance
public float GridCover(float2 Place, float2 Pixel, float Least, bool FlatWidth)
{
    float Cover = 0.0;
    for (int Index = 0; Index < 4; ++Index)
    {
        FGridLevel Level = GridLevels[Index];
        Level.Width = FlatWidth ? 0.0 : Level.Width;
        Cover = max(Cover, LevelCover(Level, Place.x, Pixel.x, Least));
        Cover = max(Cover, LevelCover(Level, Place.y, Pixel.y, Least));
    }
    return Cover;
}

// How far a surface must turn away from an object's axis, as the sine of the angle, before the lines across
// that axis start to show on it and where they show in full: about 20 and 45 degrees. So a face shows only the
// lines of the two axes it lies along, and a gentle ramp no stray ones
static const float2 SlopeShown = float2(0.35, 0.7);

// How much the lines of squares Square centimeters wide, and of ten in each, cover a pixel of an object: the
// squares lie along the object's own axes and start at Corner, a corner of its box in its own space. Rows
// place the object in the world, Position is the pixel's place and AcrossX and AcrossY how that changes to the
// next pixels, all relative to Eye but Rows, and Normal is the surface's. 1 is the middle of a large line
public float SurfaceGridCover(float4 Rows[3], float3 Corner, float Square, float3 Eye, float3 Position,
                              float3 AcrossX, float3 AcrossY, float3 Normal)
{
    const float3 Origin = float3(Rows[0].w, Rows[1].w, Rows[2].w);
    const float ToLevel = GridLevels[1].Cell / Square;
    float Cover = 0.0;
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        const float3 Column = float3(Rows[0][Axis], Rows[1][Axis], Rows[2][Axis]);
        const float Length = max(length(Column), 1e-4);
        const float3 Way = Column / Length;
        const float Along = dot(Way, Normal);
        const float Slope = sqrt(saturate(1.0 - Along * Along));
        const float Weight = smoothstep(SlopeShown.x, SlopeShown.y, Slope);
        if (Weight <= 0.0)
        {
            continue;
        }

        // The eye is brought into one square before the pixel's place is added, so lines stay still far from the
        // world's origin
        const float FromCorner = dot(Way, Eye - Origin) - Corner[Axis] * Length;
        const float Place = (FromCorner - floor(FromCorner / Square) * Square + dot(Way, Position)) * ToLevel;
        const float Pixel = length(float2(dot(Way, AcrossX), dot(Way, AcrossY))) * ToLevel;
        for (int Index = 0; Index < 2; ++Index)
        {
            // Measured along the axis a line is narrower than on the slope it lies on
            FGridLevel Level = GridLevels[Index];
            Level.Width *= Slope;
            Cover = max(Cover, Weight * LevelCover(Level, Place, Pixel, 1.0));
        }
    }
    return Cover / GridLevels[1].Strength;
}
