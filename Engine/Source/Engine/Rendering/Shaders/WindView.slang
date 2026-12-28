// The wind over the ground, drawn over the tonemapped image: an arrow in each cell of the ground, how fast the air moves, and
// what is pushed aside

import PostProcess;
import Wind;

struct FWindViewConstants
{
    FWind* Wind;
    FPostProcessScene* Scene;

    // The part of the target the scene covers, in pixels
    float2 ViewportPosition;
    float2 ViewportSize;

    // What to draw, one bit for each
    uint Shown;

    // The colors of the arrows, of those that a wind source moves, and of what is pushed aside, in eight bits per channel
    uint WindColor;
    uint SourceColor;
    uint PushColor;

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
static const float LeastOpacity = 0.35;
static const float ClearSpeed = 550.0;

// Half of the width of an arrow's line, how long its head is at most, and how far the shade around it reaches, in pixels of a
// picture that is 1080 high
static const float LineSide = 2.0;
static const float HeadLength = 15.0;
static const float Shade = 3.0;

// How much of the arrow its head takes at most, and how wide the head is on each side, as a share of its length
static const float MostHead = 0.45;
static const float HeadSide = 0.55;

// A line is not thinner than in a picture of this share of that height, and on what is pushed aside arrows are smaller
static const float LeastScale = 0.7;
static const float PushScale = 0.75;

// How dark the shade around an arrow is, so that it shows on bright ground too
static const float ShadeOpacity = 0.35;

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

// A corner of the room for an arrow
struct FArrowOutput
{
    float4 Position : SV_Position;

    // Where it is on the picture, seen from the arrow's end: along the arrow, and across it, in pixels
    noperspective float2 Place;

    // How far in front of the eye it is, in centimeters
    noperspective float Distance;

    // How long the arrow is on the picture, in pixels, and how large a pixel of a picture that is 1080 high is
    nointerpolation float Length;
    nointerpolation float Scale;
    nointerpolation float Opacity;
    nointerpolation float3 Color;

    // How far the scene can be in front of the arrow before it hides the arrow, in centimeters
    nointerpolation float Hidden;
};

// The arrow of a cell
struct FArrow
{
    // Its middle, seen from the eye
    float3 Middle;

    // Where it points, and how long it is; 0 for none
    float2 Way;
    float Length;
    float Opacity;
    float3 Color;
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
        Arrow.Color = UnpackColor(bSource ? Constants.SourceColor : Constants.WindColor).rgb;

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
        Arrow.Color = lerp(UnpackColor(Constants.PushColor).rgb, float3(1.0), 0.7);
        Arrow.Opacity = saturate(2.0 * GetCellPixels(Scene, Arrow.Middle, PushCell) / PushCellPixels - 1.0);
    }
    return Arrow;
}

// Two triangles for the arrow of each cell. The arrow is as thin on the picture far away as it is near
[shader("vertex")]
FArrowOutput ArrowVertexMain(uint Vertex : SV_VertexID, uint Index : SV_InstanceID)
{
    FPostProcessInput Picture = {};
    Picture.Scene = Constants.Scene;
    const FPostProcessScene Scene = *Constants.Scene;
    const int2 Cell = int2(int(Index) % GridCells, int(Index) / GridCells % GridCells) - GridCells / 2;
    const uint Level = Index / uint(GridCells * GridCells);
    const bool bPush = Level == CellSizes;
    FArrow Arrow = {};
    if ((Constants.Shown & (bPush ? ShowPushes : ShowArrows)) != 0)
    {
        Arrow = bPush ? GetPushArrow(Picture, Cell) : GetWindArrow(Picture, Cell, Level);
    }

    // Behind the far end, so nothing is drawn
    FArrowOutput Output = {};
    Output.Position = float4(0.0, 0.0, 2.0, 1.0);
    const float3 Half = float3(Arrow.Way, 0.0) * (0.5 * Arrow.Length);
    const float3 From = GetPicturePlace(Scene, Arrow.Middle - Half);
    const float3 To = GetPicturePlace(Scene, Arrow.Middle + Half);
    const bool bBehindEye = Scene.OrthographicDepth <= 0.0 && min(From.z, To.z) <= Scene.NearClip;
    if (Arrow.Length <= 0.0 || Arrow.Opacity <= 0.0 || bBehindEye)
    {
        return Output;
    }
    const float2 Pixels = 0.5 * Constants.ViewportSize;
    const float2 Along = (To.xy - From.xy) * Pixels;
    Output.Length = length(Along);
    Output.Scale = max(Constants.ViewportSize.y / 1080.0, LeastScale) * (bPush ? PushScale : 1.0);
    if (Output.Length < 2.0 * LineSide * Output.Scale)
    {
        return Output;
    }
    const float2 Way = Along / Output.Length;
    const float2 Corner = float2(Vertex == 1 || Vertex == 2 || Vertex == 4 ? 1.0 : 0.0, Vertex == 2 || Vertex == 4 || Vertex == 5 ? 1.0 : -1.0);
    const float Room = (HeadSide * HeadLength + Shade + 1.0) * Output.Scale;
    Output.Place = float2(lerp(-Room, Output.Length + Room, Corner.x), Corner.y * Room);
    Output.Position = float4(From.xy + (Way * Output.Place.x + float2(-Way.y, Way.x) * Output.Place.y) / Pixels, 0.5, 1.0);
    Output.Distance = lerp(From.z, To.z, Corner.x);
    Output.Opacity = Arrow.Opacity;
    Output.Color = Arrow.Color;
    Output.Hidden = 2.0 * (bPush ? PushCell : LeastCell * float(1u << Level));
    return Output;
}

// How far Place is outside of an arrow of Length, in pixels; below 0 inside. Its line has round ends
float GetDistanceTo(float2 Place, float Length, float Scale)
{
    const float Head = min(HeadLength * Scale, MostHead * Length);
    const float ToLine = length(Place - float2(clamp(Place.x, 0.0, Length - 0.7 * Head), 0.0)) - LineSide * Scale;
    const float ToHead = max(Length - Head - Place.x, (abs(Place.y) - HeadSide * (Length - Place.x)) / length(float2(1.0, HeadSide)));
    return min(ToLine, ToHead);
}

// An arrow with a soft shade around it
[shader("fragment")]
float4 ArrowFragmentMain(FArrowOutput Input) : SV_Target
{
    FPostProcessInput Picture = {};
    Picture.Scene = Constants.Scene;
    const float2 Coordinate = (Input.Position.xy - Constants.ViewportPosition) / Constants.ViewportSize;
    if (Input.Distance - ReadDistance(Picture, Coordinate) > Input.Hidden)
    {
        discard;
    }
    const float Outside = GetDistanceTo(Input.Place, Input.Length, Input.Scale);
    const float Dark = saturate(1.0 - Outside / (Shade * Input.Scale));
    const float4 Shaded = PutOver(float4(0.0), float3(0.0), ShadeOpacity * Dark * Dark);
    return PutOver(Shaded, Input.Color, saturate(0.5 - Outside)) * Input.Opacity;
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
