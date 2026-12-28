// How the wind moves the meshes that are soft: every pass that places a corner of a mesh asks here, so the mesh, its
// shadow and its outline stay together. LWindFieldLibrary knows the same gusts and the same reach on the CPU
module Wind;

import Instance;
import Pushes;

// A ball of moving air
public struct FWindSource
{
    // Its middle, in the world, and how far it reaches, in centimeters
    public float3 Place;
    public float Radius;

    // The arrow that it blows along or around, and the most that it moves the air, in centimeters per second
    public float3 Direction;
    public float Speed;

    // 0 along the arrow, 1 away from the middle, 2 around the arrow
    public uint Flow;
    public uint3 Unused;
};

// What solid things change of the wind around an eye: cells in floors over the ground, that stay where they are in the world. The
// height of the ground in each column follows, row by row, and then the cells, floor by floor
public struct FWindGridHead
{
    // The first cell, counted from the world's first origin
    public int2 First;

    // The most that a cell changes of the wind along an axis, in centimeters per second, and how many floors there are
    public float Most;
    public int Floors;
};

// The wind at one moment
public struct FWindState
{
    // The way it blows, along the ground
    public float2 Direction;

    // How far it blew since the start, which moves the gusts, and how far the world's origin moved, in centimeters
    public float2 Drift;
    public float2 Origin;

    // Its speed in centimeters per second, and how much of it comes and goes, from 0 to 1
    public float Speed;
    public float Gusts;

    // How large a gust is, in centimeters
    public float GustSize;

    // The seconds that swings go by, from 0 to 1000, after which each swing is where it began
    public float Time;

    // How far the world's origin moved up, in centimeters
    public float OriginHeight;

    // What moves the air at some places besides
    public uint SourceCount;
    public FWindSource* Sources;

    // The map of what is pushed aside, null for nothing, its first cell, how many it has along each side, and how large one is
    public FPush* Pushes;
    public int2 FirstPush;
    public int PushCells;
    public float PushCellSize;

    // What solid things change of the wind, in the last two steps of the air, null for nothing, and how far it is from the first to
    // the second, from 0 to 1
    public FWindGridHead* Grids[2];
    public float GridShare;
    public float Unused;
};

// A way that the wind moves placed meshes: the most that each value of their parts is, for what stands and what hangs
public struct FSwayKind
{
    public FSway Stands;
    public FSway Hangs;
};

// All that the passes of one view know of the wind
public struct FWind
{
    // The wind now, and when the view was last drawn
    public FWindState Now;
    public FWindState Last;

    // By batch: how the wind moves its part of a mesh
    public FSway* Sways;

    // The ways that placed meshes sway, by the number in their flags less one
    public FSwayKind* Kinds;

    // By primitive: what moves it now. SwayForce.slang finds it before anything is drawn
    public FSwayForce* Forces;
};

// Whether the pipeline is made for a view with something that sways: without, it costs nothing. LVulkanPipelinesLibrary sets it
[[vk::constant_id(0)]]
public const bool bWindBlows = false;

// The speed that a bend is given for, in centimeters per second
public static const float UsualSpeed = 500.0;

// The most that anything bends, in radians: a storm lays grass flat, and does not push it into the ground
public static const float MostBend = 1.4;

// What hangs swings out as far as something of this length bends, in centimeters
public static const float HangLength = 100.0;

// How many cells a grid has along each side, how large a cell is, in centimeters, and over how many cells it fades where it ends,
// as FWindGrid has them
static const int GridAcross = 64;
static const float GridCell = 100.0;
static const float GridFade = 4.0;

// How far from where it is held something flutters in full, in centimeters
static const float FlutterFrom = 50.0;

// The most that something is pushed over, in radians, which lays grass on the ground. What bends SoftBend in the usual wind
// goes half as far
public static const float MostPushed = 2.4;
static const float SoftBend = 0.15;

// How something is moved: how far, and the turn of its surface
public struct FSwayed
{
    public float3 Offset;
    public float3 Axis;
    public float Angle;
};

// True when the wind moves Primitive, or some of it
public bool Sways(FPrimitive Primitive)
{
    return bWindBlows && MaySway(Primitive);
}

// A number from 0 to 1 for each cell of the ground
float GetCellNumber(int2 Cell)
{
    uint Hash = uint(Cell.x) * 374761393u + uint(Cell.y) * 668265263u;
    Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
    return float(Hash ^ (Hash >> 16)) * (1.0 / 4294967296.0);
}

// Numbers from 0 to 1 that change smoothly over the ground
float GetGroundNoise(float2 Place)
{
    const int2 Cell = int2(floor(Place));
    const float2 In = Place - floor(Place);
    const float2 Share = In * In * (3.0 - 2.0 * In);
    return lerp(lerp(GetCellNumber(Cell), GetCellNumber(Cell + int2(1, 0)), Share.x),
                lerp(GetCellNumber(Cell + int2(0, 1)), GetCellNumber(Cell + int2(1, 1)), Share.x), Share.y);
}

// The speed of Wind at Place on the ground, relative to the world's origin
public float GetWindSpeed(FWindState Wind, float2 Place)
{
    const float2 At = (Place - Wind.Drift) / Wind.GustSize;
    const float Noise = 0.7 * GetGroundNoise(At) + 0.3 * GetGroundNoise(At * 2.7);
    return Wind.Speed * (1.0 + Wind.Gusts * clamp((Noise - 0.5) * 2.6, -1.0, 1.0));
}

// The air that the sources of Wind move at Place in the world, in centimeters per second, as LWindFieldLibrary has it
public float3 GetSourcesAir(FWindState Wind, float3 Place)
{
    float3 Air = float3(0.0);
    for (uint Index = 0; Index < Wind.SourceCount; ++Index)
    {
        const FWindSource Source = Wind.Sources[Index];
        const float3 Away = Place - Source.Place;
        const float Share = 1.0 - dot(Away, Away) / (Source.Radius * Source.Radius);
        if (Share > 0.0)
        {
            const float3 Way = Source.Flow == 1 ? Away : cross(Source.Direction, Away);
            Air += (Source.Flow == 0 ? Source.Direction : Way / max(length(Way), 0.1 * Source.Radius)) * (Source.Speed * Share);
        }
    }
    return Air;
}

// A cell of Changes, as shares of the most from -1 to 1
float3 GetGridCell(uint2* Changes, int Index)
{
    const uint2 Cell = Changes[Index];
    return float3(int3(int(Cell.x << 16) >> 16, int(Cell.x) >> 16, int(Cell.y << 16) >> 16)) / 32767.0;
}

// What the solid things of Grid change of the air at Place, measured from the world's first origin, as LWindFieldLibrary has it
float3 GetGridChange(FWindGridHead* Grid, float3 Place)
{
    // Between the middles of the cells around it
    const FWindGridHead Head = *Grid;
    const float2 At = Place.xy / GridCell - 0.5 - float2(Head.First);
    const float Inside = min(min(At.x, At.y), float(GridAcross - 1) - max(At.x, At.y));
    if (!(Inside > 0.0))
    {
        return float3(0.0);
    }
    const int2 Cell = int2(At);
    const float2 In = At - float2(Cell);
    const int Lowest = Cell.y * GridAcross + Cell.x;
    float* Grounds = (float*)(Grid + 1);
    const float Height = lerp(lerp(Grounds[Lowest], Grounds[Lowest + 1], In.x),
                              lerp(Grounds[Lowest + GridAcross], Grounds[Lowest + GridAcross + 1], In.x), In.y);
    const float Above = (Place.z - Height) / GridCell;
    const float AtFloor = max(Above - 0.5, 0.0);

    // Nothing below the ground, such as in a cave, where the grid does not reach
    const float Share = saturate(min(Inside, float(Head.Floors - 1) - AtFloor) / GridFade) * saturate(Above + 3.0) * Head.Most;
    if (!(Share > 0.0))
    {
        return float3(0.0);
    }
    const int Floor = int(AtFloor);
    const float InFloor = AtFloor - float(Floor);
    uint2* Changes = (uint2*)(Grounds + GridAcross * GridAcross);
    float3 Change = float3(0.0);
    for (int Corner = 0; Corner < 8; ++Corner)
    {
        const int3 Step = int3(Corner & 1, (Corner >> 1) & 1, Corner >> 2);
        const int Index = (Floor + Step.z) * GridAcross * GridAcross + Lowest + Step.y * GridAcross + Step.x;
        const float3 Part = select(Step == 1, float3(In, InFloor), 1.0 - float3(In, InFloor));
        Change += GetGridCell(Changes, Index) * (Part.x * Part.y * Part.z);
    }
    return Change * Share;
}

// True when solid things may change the wind somewhere
public bool HasGrid(FWindState Wind)
{
    return Wind.Grids[0] != nullptr || Wind.Grids[1] != nullptr;
}

// What solid things change of the air at Place in the world, in centimeters per second
public float3 GetSolidChange(FWindState Wind, float3 Place)
{
    const float3 From = Place - float3(Wind.Origin, Wind.OriginHeight);
    float3 Change = float3(0.0);
    if (Wind.Grids[0] != nullptr)
    {
        Change += GetGridChange(Wind.Grids[0], From) * (1.0 - Wind.GridShare);
    }
    if (Wind.Grids[1] != nullptr)
    {
        Change += GetGridChange(Wind.Grids[1], From) * Wind.GridShare;
    }
    return Change;
}

// How fast the air moves at Place in the world, and which way, in centimeters per second: the wind with its gust, its sources, and
// how it goes around what is solid
public float3 GetAir(FWindState Wind, float3 Place)
{
    return float3(Wind.Direction * GetWindSpeed(Wind, Place.xy), 0.0) + GetSourcesAir(Wind, Place) + GetSolidChange(Wind, Place);
}

// Which way, and how much, from 0 to 1, something pushes what is at Place in the world
public float2 GetPush(FWindState Wind, float3 Place)
{
    if (Wind.Pushes == nullptr)
    {
        return float2(0.0);
    }
    const float2 At = (Place.xy - Wind.Origin) / Wind.PushCellSize - 0.5;
    const int2 Cell = int2(floor(At));
    if (!HoldsPush(Wind.FirstPush, Wind.PushCells, Cell) || !HoldsPush(Wind.FirstPush, Wind.PushCells, Cell + 1))
    {
        return float2(0.0);
    }
    const float2 In = At - floor(At);
    const float Height = Place.z - Wind.OriginHeight;
    float2 Way = float2(0.0);
    for (int Corner = 0; Corner < 4; ++Corner)
    {
        // Only what is about as high: nobody pushes the plants a floor below
        const int2 Step = int2(Corner & 1, Corner >> 1);
        const FPush Push = Wind.Pushes[GetPushIndex(Wind.PushCells, Cell + Step)];
        const float High = saturate(2.0 - abs(Height - Push.Height) / max(Push.Radius, 1.0));
        const float2 Share = select(Step == 1, In, 1.0 - In);
        Way += Push.Way * (High * Share.x * Share.y);
    }
    return Way;
}

// How much of a push gets through to what sways as Sway says, Distance from where it is held, from 0 to 1: what walks by
// pushes soft plants down, and hardly moves a trunk
public float GetSoftness(FSway Sway, float Distance)
{
    const float Soft = pow(Sway.Bend * Distance / SoftBend, 4.0);
    return Soft / (Soft + 1.0);
}

// Way, a direction along or out of the surface, turned as Swayed turns it
public float3 TurnSwayed(FSwayed Swayed, float3 Way)
{
    const float Cosine = cos(Swayed.Angle);
    return Way * Cosine + cross(Swayed.Axis, Way) * sin(Swayed.Angle) + Swayed.Axis * (dot(Swayed.Axis, Way) * (1.0 - Cosine));
}

// How strong the air of Force is, as times the usual wind. Behind something solid it may blow back a little
public float GetStrength(FSwayForce Force)
{
    return abs(Force.Gust) + length(Force.Air);
}

// What Wind does where Primitive stands, as if something may push all of it
public FSwayForce GetForce(FPrimitive Primitive, FWindState Wind)
{
    const float3 Held = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w);
    FSwayForce Force;
    Force.Air = GetSourcesAir(Wind, Held) / UsualSpeed;
    Force.Gust = GetWindSpeed(Wind, Held.xy) / UsualSpeed;
    if (HasGrid(Wind))
    {
        // What goes along the wind makes its gust weaker or stronger, and only the rest is air of its own
        const float3 Change = GetSolidChange(Wind, Held) / UsualSpeed;
        const float Along = dot(Change.xy, Wind.Direction);
        Force.Gust += Along;
        Force.Air += Change - float3(Wind.Direction * Along, 0.0);
    }
    Force.Push = 1.0;
    Force.Reach = 0.0;
    return Force;
}

// How Wind, with the Force it has where Primitive stands, moves the point of it that is at Place, relative to Eye, when
// nothing blows
public FSwayed GetSway(FPrimitive Primitive, FSway Sway, FWindState Wind, FSwayForce Force, float3 Eye, float3 Place)
{
    FSwayed Swayed = {};
    if (Sway.Bend == 0.0 && Sway.Flutter == 0.0)
    {
        return Swayed;
    }

    // From where it is held to the point: up for what stands, and any way for what hangs
    const float3 Held = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w) - Eye;
    const float3 Away = Place - Held;
    const float3 Up = float3(Primitive.Rows[0].z, Primitive.Rows[1].z, Primitive.Rows[2].z);
    const bool bHangs = Sway.HeldAt != 0;
    const float3 Way = bHangs ? Away : Up;
    const float Length = length(Way);
    if (Length < 1e-4)
    {
        return Swayed;
    }
    const float3 Along = Way / Length;
    const float Distance = max(dot(Away, Along), 0.0);

    // What stands side by side swings a little later each, as the wind reaches it later
    const float2 Ground = Held.xy + Eye.xy;
    const float Strength = GetStrength(Force);
    const float Later = dot(Ground - Wind.Origin, float2(0.011, 0.007));
    const float Turn = 2.0 * 3.14159265 * Sway.Swings * Wind.Time;
    const float Lean = 1.0 + 0.25 * sin(Turn + Later) + 0.1 * sin(3.0 * Turn + 2.3 * Later);
    const float Aside = 0.2 * sin(2.0 * Turn + 1.7 * Later);
    const float3 Air = float3(Wind.Direction * Force.Gust, 0.0) + Force.Air;
    const float3 Push = Air * Lean + float3(-Air.y, Air.x, 0.0) * Aside;

    // What stands bends along an arc, so it keeps its length. What hangs turns around its top as one piece
    const float3 Across = bHangs ? Push : Push - Along * dot(Push, Along);
    const float Pressure = length(Across);
    const float Wanted = Sway.Bend * Pressure * (bHangs ? HangLength : Distance);
    float Angle = Wanted / (1.0 + Wanted / MostBend);
    float3 Side = Across / max(Pressure, 1e-6);
    if (!bHangs)
    {
        const float2 Push = Force.Push > 0.0 ? GetPush(Wind, Place + Eye) : float2(0.0);
        const float2 Pushed = Push * (MostPushed * GetSoftness(Sway, Distance));
        const float3 Both = Side * Angle + float3(Pushed, 0.0) - Along * dot(float3(Pushed, 0.0), Along);
        const float Whole = length(Both);
        Side = Both / max(Whole, 1e-6);
        Angle = min(Whole, MostPushed);
    }
    if (Angle > 1e-5 && bHangs)
    {
        Swayed.Axis = cross(float3(0.0, 0.0, -1.0), Side);
        Swayed.Angle = Angle;
        Swayed.Offset = TurnSwayed(Swayed, Away) - Away;
    }
    else if (Angle > 1e-5)
    {
        const float Half = 0.5 * Angle;
        const float Chord = sin(Half) / Half;
        Swayed.Offset = Distance * (Side * (Chord * sin(Half)) - Along * (1.0 - sin(Angle) / Angle));
        Swayed.Axis = cross(Along, Side);
        Swayed.Angle = Angle;
    }
    if (Sway.Flutter > 0.0)
    {
        const float Near = dot(Away, float3(0.09, 0.07, 0.11)) + Later;
        const float3 Shake = float3(sin(5.0 * Turn + Near), sin(7.0 * Turn + 1.3 * Near + 1.0), 0.6 * sin(6.0 * Turn + 0.8 * Near + 2.0));
        Swayed.Offset += Shake * (0.58 * Sway.Flutter * Strength * saturate(Distance / FlutterFrom));
    }
    return Swayed;
}

// Where the point of Primitive, which is Index, and of its run in Batch that is at Place without wind is now, both
// relative to Eye
public float3 SwayPlace(FWind* Wind, FPrimitive Primitive, uint Index, uint Batch, float3 Eye, float3 Place)
{
    if (!Sways(Primitive))
    {
        return Place;
    }
    return Place + GetSway(Primitive, Wind.Sways[Batch], Wind.Now, Wind.Forces[Index], Eye, Place).Offset;
}
