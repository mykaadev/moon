// What the wind, and what walks by, does to each placed mesh: once where it stands, so its corners need not ask again. The
// culling reads how far it moves, and its shadow how fast, so a storm at one place makes no other plant larger
import Instance;
import Pushes;
import Wind;

struct FSwayForceConstants
{
    FWind* Wind;
    FPrimitive* Primitives;

    // By primitive: what moves it now, and what the pages of the shadow map read
    FSwayForce* Forces;
    FSwayMove* Moves;

    // How many primitives there are, free ones too
    uint Count;

    // The seconds since the view was last drawn, and 1 when the wind changed otherwise than with time
    float Passed;
    uint Jumped;
    uint Unused;
};

[[vk::push_constant]]
ConstantBuffer<FSwayForceConstants> Constants;

// The most and the least that the swings of a plant make of the wind, how fast they change along it and across it, for each
// radian that a swing goes on, and how fast its shaking does
static const float MostSwing = 1.365;
static const float LeastSwing = 0.65;
static const float SwingAlong = 0.55;
static const float SwingAcross = 0.4;
static const float FlutterTurns = 4.1;

// How much what moves a plant may change until the next frame
struct FForceChange
{
    float Wind;
    float Push;
};

// How far something that sways as Sway moves at the most, Length centimeters from where it is held: x now, and y in a frame
float2 GetMoves(FSway Sway, FSwayForce Force, FForceChange Change, float Length)
{
    if (Sway.Bend == 0.0 && Sway.Flutter == 0.0)
    {
        return float2(0.0);
    }
    const bool bHangs = Sway.HeldAt != 0;
    const float Strength = Force.Gust + length(Force.Air);
    const float Turn = 2.0 * 3.14159265 * Sway.Swings * Constants.Passed;
    const float Free = Sway.Bend * (bHangs ? HangLength : Length);
    const float Wanted = Free * Strength * MostSwing;
    const float Soft = bHangs ? 0.0 : MostPushed * GetSoftness(Sway, Length);
    const float Bent = Wanted / (1.0 + Wanted / MostBend);
    const float Arm = bHangs ? Length : 0.5 * Length;
    const float Angle = bHangs ? Bent : min(Bent + Soft * Force.Push, MostPushed);

    // The further something is bent already, the less a stronger wind still moves it, and most of all along the wind
    const float Stiffer = 1.0 / (1.0 + Free * Strength * LeastSwing / MostBend);
    const float Swinging = Free * Strength * Turn * Stiffer * length(float2(SwingAlong * Stiffer, SwingAcross));
    const float Bending = Swinging + Free * MostSwing * Stiffer * Change.Wind + Soft * Change.Push;
    const float Shaking = Sway.Flutter * (Strength * Turn * FlutterTurns + Change.Wind);
    return float2(Arm * Angle + Sway.Flutter * Strength, Arm * Bending + Shaking);
}

// How much something pushes what stands within Length of Place in the world: x now, and y how much that changed
float2 GetMostPush(FWindState Wind, float3 Place, float Length)
{
    if (Wind.Pushes == nullptr)
    {
        return float2(0.0);
    }

    // A square of cells more on each side, as a point between cells is pushed by all four
    const int PushSquares = Wind.PushCells / PushSquare;
    const float2 At = (Place.xy - Wind.Origin) / Wind.PushCellSize - float2(Wind.FirstPush);
    const float Reach = Length / Wind.PushCellSize + 1.0;
    const int2 Low = max(int2(floor((At - Reach) / PushSquare)), 0);
    const int2 High = min(int2(floor((At + Reach) / PushSquare)), PushSquares - 1);
    float2* Squares = GetPushSquares(Wind.Pushes, Wind.PushCells);
    float2 Most = float2(0.0);
    for (int Row = Low.y; Row <= High.y; ++Row)
    {
        for (int Column = Low.x; Column <= High.x; ++Column)
        {
            Most = max(Most, Squares[Row * PushSquares + Column]);
        }
    }
    return Most;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void ForceMain(uint3 Thread : SV_DispatchThreadID)
{
    const uint Index = Thread.x;
    if (Index >= Constants.Count)
    {
        return;
    }
    const FPrimitive Primitive = Constants.Primitives[Index];
    if (!MaySway(Primitive))
    {
        return;
    }
    const FWindState Now = Constants.Wind.Now;
    const FWindState Last = Constants.Wind.Last;
    const float3 Held = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w);
    const float Length = length(Primitive.Sphere.xyz - Held) + Primitive.Sphere.w;
    const FSwayForce Before = GetForce(Primitive, Last);
    const float2 Push = GetMostPush(Now, Held, Length);
    FSwayForce Force = GetForce(Primitive, Now);
    Force.Push = Push.x;
    FForceChange Change;
    Change.Wind = abs(Force.Gust - Before.Gust) + length(Force.Air - Before.Air);
    Change.Push = Push.y;
    const FSwayKind Kind = Constants.Wind.Kinds[(Primitive.Flags >> 16) - 1];
    const float2 Moves = max(GetMoves(Kind.Stands, Force, Change, Length), GetMoves(Kind.Hangs, Force, Change, Length));
    Force.Reach = Moves.x;
    Constants.Forces[Index] = Force;

    // Where its shadow was counts as well as where it is
    const bool bJumped = Constants.Jumped != 0;
    FSwayMove Move;
    Move.Reach = bJumped ? MostBend * Length : Moves.x + Moves.y;
    Move.Moved = bJumped ? 1e9 : Moves.y;
    Constants.Moves[Index] = Move;
}
