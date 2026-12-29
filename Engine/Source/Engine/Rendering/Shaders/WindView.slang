// The wind over the ground: how fast the air moves and what is pushed aside as colors over the tonemapped image, and an arrow in
// each cell of the ground, which goes to the debug drawing

import DebugDraw;
import PostProcess;
import Wind;

struct FWindViewConstants
{
    FWind* Wind;
    FPostProcessScene* Scene;

    // Where the arrows go
    FDebugShapes* Shapes;

    // The part of the target the scene covers, in pixels
    float2 ViewportPosition;
    float2 ViewportSize;

    // What to draw, one bit for each
    uint Shown;

    // The colors of the arrows, of those that a wind source moves, and of what is pushed aside and its arrows, in eight bits per
    // channel
    uint WindColor;
    uint SourceColor;
    uint PushColor;
    uint PushArrowColor;

    // The colors of the speeds, from the slowest to the fastest
    uint SpeedColors[5];
};

[[vk::push_constant]]
ConstantBuffer<FWindViewConstants> Constants;

// The bits of Shown
static const uint ShowArrows = 1;
static const uint ShowGusts = 2;
static const uint ShowPushes = 4;

// The speed of the first color, in centimeters per second. Each color after it is twice as fast
static const float FirstSpeed = 125.0;

// How much of the ground the colors hide
static const float SpeedOpacity = 0.6;
static const float PushOpacity = 0.7;

// The sizes of the cells with an arrow, in centimeters: each size is twice the one before it
static const float LeastCell = 100.0;
static const uint CellSizes = 5;

// How many pixels a cell covers at least, as if seen from halfway between above and the side
static const float CellPixels = 44.0;

// The cells of the arrows on what is pushed aside, in centimeters, and how many pixels one covers at least
static const float PushCell = 50.0;
static const float PushCellPixels = 14.0;

// Each size has a square of cells around the eye, this many wide
static const int GridCells = 64;

// A cell is cut into four when it is nearer than this many times its size. Then the square of the smaller cells reaches it
static const float MostCells = 15.0;

// An arrow is between these shares of its cell long, and halfway between them at this speed
static const float ShortestArrow = 0.2;
static const float LongestArrow = 0.85;
static const float HalfSpeed = 500.0;

// How clear the arrow of the slowest air is, and from which speed on arrows are not see-through
static const float LeastOpacity = 0.8;
static const float ClearSpeed = 550.0;

// How wide the lines of an arrow are, in pixels of a picture that is 1080 high, and on what is pushed aside. They are not thinner
// than in a picture of the least share of that height
static const float LineWidth = 3.5;
static const float PushLineWidth = 2.5;
static const float LeastScale = 0.7;

// The least push and the least speed that have an arrow
static const float LeastPush = 0.08;
static const float LeastSpeed = 5.0;

// From how much of the air on, in centimeters per second, an arrow has the color of a wind source
static const float LeastSourceSpeed = 50.0;

// How many points above each other are tried to find the ground, and how often the step it is in is halved after that
static const uint GroundSteps = 48;
static const uint GroundHalvings = 9;

// The lowest and the highest place that is looked at, as angles from the horizon
static const float LowestAngle = -1.5;
static const float HighestAngle = 1.0;

// How high above the ground an arrow lies, as a share of its cell
static const float ArrowHeight = 0.05;

// The arrow of a cell
struct FArrow
{
    // Its middle, seen from the eye
    float3 Middle;

    // Where it points, and how long it is; 0 for none
    float2 Way;
    float Length;
    float Opacity;

    // Red in the lowest byte
    uint Color;
};

// One triangle that covers the scene's part of the target
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Under with Color over it, as much as Cover says. Both are premultiplied by opacity
float4 PutOver(float4 Under, float3 Color, float Cover)
{
    return float4(Color * Cover, Cover) + Under * (1.0 - Cover);
}

// Where the picture shows Away, which is seen from the eye: from -1 to 1 to the right and down, and how far away it is
float3 GetPicturePlace(FPostProcessScene Scene, float3 Away)
{
    const float Distance = dot(Away, Scene.Forward);
    const float2 Place = float2(dot(Away, Scene.Right) / dot(Scene.Right, Scene.Right), -dot(Away, Scene.Up) / dot(Scene.Up, Scene.Up));
    return float3(Scene.OrthographicDepth > 0.0 ? Place : Place / max(Distance, 1e-3), Distance);
}

// How far Away is behind what the picture shows there, in centimeters; below 0 in front of it. False outside of the picture
bool GetBehind(FPostProcessInput Picture, float3 Away, out float Behind)
{
    const float3 Place = GetPicturePlace(*Picture.Scene, Away);
    Behind = 0.0;
    if (any(abs(Place.xy) > 1.0) || (Picture.Scene.OrthographicDepth <= 0.0 && Place.z <= Picture.Scene.NearClip))
    {
        return false;
    }
    Behind = Place.z - ReadDistance(Picture, Place.xy * 0.5 + 0.5);
    return true;
}

// The height of step Step above or below the eye
float GetStepHeight(FPostProcessScene Scene, float Distance, float Step)
{
    const float Share = Step / float(GroundSteps);
    return Scene.OrthographicDepth > 0.0 ? lerp(-2.0, 2.0, Share) * Scene.OrthographicDepth
                                         : Distance * tan(lerp(LowestAngle, HighestAngle, Share));
}

// Finds how high the ground is at Place, seen from the eye, with the depth image: going up from far below, it is where a point
// comes out from behind the picture. False when something hides the ground, or when it is outside of the picture
bool FindGround(FPostProcessInput Picture, float2 Place, float Size, out float Height)
{
    const FPostProcessScene Scene = *Picture.Scene;
    const float Distance = max(length(Place), 1.0);
    Height = 0.0;
    bool bWasBehind = false;
    for (uint Step = 0; Step <= GroundSteps; ++Step)
    {
        float Behind;
        const bool bSeen = GetBehind(Picture, float3(Place, GetStepHeight(Scene, Distance, float(Step))), Behind);
        if (bSeen && Behind <= 0.0)
        {
            if (!bWasBehind)
            {
                return false;
            }
            float Low = float(Step) - 1.0;
            float High = float(Step);
            float Gap = 0.0;
            for (uint Halving = 0; Halving < GroundHalvings; ++Halving)
            {
                const float Middle = 0.5 * (Low + High);
                float Here;
                if (GetBehind(Picture, float3(Place, GetStepHeight(Scene, Distance, Middle)), Here) && Here > 0.0)
                {
                    Low = Middle;
                    Gap = Here;
                }
                else
                {
                    High = Middle;
                }
            }
            Height = GetStepHeight(Scene, Distance, High);

            // The edge of something far in front of the place is not its ground
            return Gap < 2.0 * Size;
        }
        bWasBehind = bSeen;
    }
    return false;
}

// How many pixels a cell of Size covers whose middle is at Away. From the side it looks flat, so it counts as smaller
float GetCellPixels(FPostProcessScene Scene, float3 Away, float Size)
{
    const float Distance = max(length(Away), 1.0);
    const bool bFlat = Scene.OrthographicDepth > 0.0;
    const float Pixel = 2.0 * length(Scene.Up) / Scene.DepthSize.y * (bFlat ? 1.0 : Distance);
    return Size / Pixel * sqrt(saturate(bFlat ? abs(Scene.Forward.z) : abs(Away.z) / Distance));
}

// About how high the ground is, seen from the eye: the lowest of what the picture shows along its lower edge
float GetGroundHeight(FPostProcessInput Picture)
{
    const uint Places = 8;
    float Height = 0.0;
    for (uint Index = 0; Index < Places; ++Index)
    {
        const float2 Coordinate = float2((float(Index) + 0.5) / float(Places), 0.99);
        if (!ShowsNothing(Picture, Coordinate))
        {
            Height = min(Height, ReadPositionFromEye(Picture, Coordinate).z);
        }
    }
    return Height;
}

// The middle of the cell of Size around Place
float2 GetMiddle(float2 Place, float Size)
{
    return (floor(Place / Size) + 0.5) * Size;
}

// Whether the cell of Size around Place is cut into four smaller ones, whose arrows stay readable. Eye is where the eye is
// among the cells, and Height is about where the ground is
bool IsCut(FPostProcessScene Scene, float2 Place, float2 Eye, float Height, float Size)
{
    const float2 Middle = GetMiddle(Place, Size) - Eye;
    return length(Middle) < MostCells * Size && GetCellPixels(Scene, float3(Middle, Height), 0.5 * Size) >= CellPixels;
}

// Finds the lowest ground of four places around Middle, so grass and what stands there does not lift the arrow
bool FindLowestGround(FPostProcessInput Picture, float2 Middle, float Size, out float Height)
{
    bool bFound = false;
    Height = 0.0;
    for (uint Corner = 0; Corner < 4; ++Corner)
    {
        const float2 Aside = float2((Corner & 1) != 0 ? 0.25 : -0.25, (Corner & 2) != 0 ? 0.25 : -0.25) * Size;
        float Here;
        if (FindGround(Picture, Middle + Aside, Size, Here))
        {
            Height = bFound ? min(Height, Here) : Here;
            bFound = true;
        }
    }
    return bFound;
}

// The arrow of the air in cell Cell, counted from the one the eye is in, among those of size Level
FArrow GetWindArrow(FPostProcessInput Picture, int2 Cell, uint Level)
{
    const FPostProcessScene Scene = *Picture.Scene;
    const FWindState Wind = Constants.Wind.Now;
    const float2 Eye = Scene.Eye.xy - Wind.Origin;
    const float Size = LeastCell * float(1u << Level);
    const float2 Place = GetMiddle(Eye, Size) + float2(Cell) * Size;
    const float Ground = GetGroundHeight(Picture);
    FArrow Arrow = {};

    // Each place has an arrow of one size: all cells around it are cut, and it is not
    for (uint Larger = CellSizes - 1; Larger > Level; --Larger)
    {
        if (!IsCut(Scene, Place, Eye, Ground, LeastCell * float(1u << Larger)))
        {
            return Arrow;
        }
    }
    float Height;
    if ((Level > 0 && IsCut(Scene, Place, Eye, Ground, Size)) || !FindLowestGround(Picture, Place - Eye, Size, Height))
    {
        return Arrow;
    }
    Arrow.Middle = float3(Place - Eye, Height + ArrowHeight * Size);
    const float3 At = Scene.Eye + Arrow.Middle;
    const float2 Air = GetAir(Wind, At).xy;
    const float Speed = length(Air);
    if (Speed > LeastSpeed)
    {
        const bool bSource = length(GetSourcesAir(Wind, At)) > LeastSourceSpeed;
        Arrow.Way = Air / Speed;
        Arrow.Length = lerp(ShortestArrow, LongestArrow, Speed / (Speed + HalfSpeed)) * Size;
        Arrow.Color = bSource ? Constants.SourceColor : Constants.WindColor;

        // Far away even the largest cells are only a few pixels
        Arrow.Opacity = saturate(2.0 * GetCellPixels(Scene, Arrow.Middle, Size) / CellPixels - 1.0) * lerp(LeastOpacity, 1.0, saturate(Speed / ClearSpeed));
    }
    return Arrow;
}

// The arrow of what is pushed aside in cell Cell, counted from the one the eye is in
FArrow GetPushArrow(FPostProcessInput Picture, int2 Cell)
{
    const FPostProcessScene Scene = *Picture.Scene;
    const FWindState Wind = Constants.Wind.Now;
    const float2 Eye = Scene.Eye.xy - Wind.Origin;
    const float2 Middle = GetMiddle(Eye, PushCell) + float2(Cell) * PushCell - Eye;
    FArrow Arrow = {};
    float Height;
    if (!FindLowestGround(Picture, Middle, PushCell, Height))
    {
        return Arrow;
    }
    Arrow.Middle = float3(Middle, Height + ArrowHeight * PushCell);
    const float2 Push = GetPush(Wind, Scene.Eye + Arrow.Middle);
    const float Strength = length(Push);
    if (Strength > LeastPush)
    {
        Arrow.Way = Push / Strength;
        Arrow.Length = LongestArrow * PushCell * sqrt(saturate(Strength));
        Arrow.Color = Constants.PushArrowColor;
        Arrow.Opacity = saturate(2.0 * GetCellPixels(Scene, Arrow.Middle, PushCell) / PushCellPixels - 1.0);
    }
    return Arrow;
}

// Adds the arrow of each cell to the debug drawing: a square of cells for each size, then one for what is pushed aside
[shader("compute")]
[numthreads(8, 8, 1)]
void ArrowMain(uint3 Thread : SV_DispatchThreadID)
{
    const uint Level = Thread.z;
    const bool bPush = Level == CellSizes;
    if ((Constants.Shown & (bPush ? ShowPushes : ShowArrows)) == 0)
    {
        return;
    }
    FPostProcessInput Picture = {};
    Picture.Scene = Constants.Scene;
    const int2 Cell = int2(Thread.xy) - GridCells / 2;
    const FArrow Arrow = bPush ? GetPushArrow(Picture, Cell) : GetWindArrow(Picture, Cell, Level);
    if (Arrow.Length <= 0.0 || Arrow.Opacity <= 0.0)
    {
        return;
    }

    // Only ground that the picture shows has one, so grass in front of it does not hide it
    const float3 Half = float3(Arrow.Way, 0.0) * (0.5 * Arrow.Length);
    const uint Opacity = uint(round(255.0 * Arrow.Opacity));
    const float Scale = max(Constants.ViewportSize.y / 1080.0, LeastScale);
    AddDebugArrow(Constants.Shapes, Arrow.Middle - Half, Arrow.Middle + Half, (Arrow.Color & 0xFFFFFF) | (Opacity << 24),
        (bPush ? PushLineWidth : LineWidth) * Scale, true);
}

// The color of air that moves Speed centimeters per second
float3 GetSpeedColor(float Speed)
{
    const float At = clamp(log2(max(Speed, 1.0) / FirstSpeed), 0.0, 4.0);
    const uint First = min(uint(At), 3);
    return lerp(UnpackColor(Constants.SpeedColors[First]).rgb, UnpackColor(Constants.SpeedColors[First + 1]).rgb, At - float(First));
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    FPostProcessInput Picture = {};
    Picture.Scene = Constants.Scene;
    const float2 Coordinate = (Input.Position.xy - Constants.ViewportPosition) / Constants.ViewportSize;
    if (ShowsNothing(Picture, Coordinate))
    {
        discard;
    }
    const FWindState Wind = Constants.Wind.Now;
    const float3 Place = ReadWorldPosition(Picture, Coordinate);
    float4 Color = float4(0.0);
    if ((Constants.Shown & ShowGusts) != 0)
    {
        Color = PutOver(Color, GetSpeedColor(length(GetAir(Wind, Place))), SpeedOpacity);
    }
    if ((Constants.Shown & ShowPushes) != 0)
    {
        Color = PutOver(Color, UnpackColor(Constants.PushColor).rgb, PushOpacity * saturate(length(GetPush(Wind, Place))));
    }
    return Color;
}
