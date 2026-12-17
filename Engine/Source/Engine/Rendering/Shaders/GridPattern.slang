// The lines of a grid on any surface, after Ben Golus, "The Best Darn Grid Shader (Yet)"
module GridPattern;

// Squares of one size
public struct FGridLevel
{
    // The side of a square and the width of its lines, in centimeters
    public float Cell;
    public float Width;

    // How strong its lines are, 0 to 1
    public float Strength;

    // How many pixels wide a square is where its lines start to show and show in full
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

// The most ground share lines cover once at their least width
static const float GridTone = 1.0 / 16.0;

// How much a line Width wide covers a pixel Pixel wide, Distance from its middle
public float LineCover(float Distance, float Width, float Pixel)
{
    return saturate((Width * 0.5 - abs(Distance)) / Pixel + 0.5);
}

// How much the lines of Level across one side cover a pixel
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

// How much the lines of every level cover a pixel, 0 to 1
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

// How far a surface must turn from an object's axis before that axis's lines show
static const float2 SlopeShown = float2(0.35, 0.7);

// How much the lines of squares Square centimeters wide cover a pixel of an object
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

        // Brings the eye into one square first, so lines stay still far from the origin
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
