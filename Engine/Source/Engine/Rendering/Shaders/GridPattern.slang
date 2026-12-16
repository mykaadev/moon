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

// How much the lines of Level cover a pixel: Place is its place from any corner of a square and
// Pixel its size, in centimeters along both sides; Least is the least width of a line, in pixels
float LevelCover(FGridLevel Level, float2 Place, float2 Pixel, float Least)
{
    float2 Cover;
    for (int Side = 0; Side < 2; ++Side)
    {
        // Everything as a share of a square
        const float Size = max(Pixel[Side] / Level.Cell, 1e-6);
        const float Distance = abs(frac(Place[Side] / Level.Cell - 0.5) - 0.5);
        const float Narrowest = Size * Least;
        const float Faint = saturate(GridTone / Narrowest);
        const float Line = LineCover(Distance, max(Level.Width / Level.Cell, Narrowest), Size) * Faint;
        Cover[Side] = lerp(Line, GridTone, smoothstep(0.25, 0.5, Size));
        if (Level.ShowFull > 0.0)
        {
            Cover[Side] *= smoothstep(Level.ShowFrom, Level.ShowFull, 1.0 / Size);
        }
    }
    return max(Cover.x, Cover.y) * Level.Strength;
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
        Cover = max(Cover, LevelCover(Level, Place, Pixel, Least));
    }
    return Cover;
}
