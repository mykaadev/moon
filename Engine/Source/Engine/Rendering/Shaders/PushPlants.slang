// Makes the map of what is pushed aside around a view from that of the frame before, and from what pushes now
import Common;
import Pushes;

// Something that pushes, and how far it reaches, in centimeters from the world's first origin
struct FPusher
{
    float3 Place;
    float Radius;
};

struct FPushConstants
{
    FPusher* Pushers;

    // The map of the frame before, null for none, and the one to make
    FPush* Last;
    FPush* Now;

    // The first cell of each
    int2 LastFirst;
    int2 First;

    uint PusherCount;

    // How much is left of what was pushed in the frame before
    float Kept;

    // How many cells the maps have along each side, and how large one is, in centimeters
    int Cells;
    float CellSize;
};

[[vk::push_constant]]
ConstantBuffer<FPushConstants> Constants;

// The most that the cells of the group are pushed, and that this changed, in steps of a thousandth
groupshared uint MostPush;
groupshared uint MostChange;

[shader("compute")]
[numthreads(PushSquare, PushSquare, 1)]
void PushMain(uint3 Thread : SV_DispatchThreadID, uint3 Group : SV_GroupID, uint Local : SV_GroupIndex)
{
    if (Local == 0)
    {
        MostPush = 0;
        MostChange = 0;
    }
    GroupMemoryBarrierWithGroupSync();
    const int2 Cell = Constants.First + int2(Thread.xy);
    FPush Push = {};
    float2 Before = float2(0.0);
    if (Constants.Last != nullptr && HoldsPush(Constants.LastFirst, Constants.Cells, Cell))
    {
        Push = Constants.Last[GetPushIndex(Constants.Cells, Cell)];
        Before = Push.Way;
        Push.Way *= Constants.Kept;
    }

    // Whatever pushes hardest wins, so grass still lies the way it was walked over once that is past
    const float2 Middle = (float2(Cell) + 0.5) * Constants.CellSize;
    float Most = length(Push.Way);
    for (uint Index = 0; Index < Constants.PusherCount; ++Index)
    {
        const FPusher Pusher = Constants.Pushers[Index];
        const float2 Away = Middle - Pusher.Place.xy;
        const float Distance = length(Away);
        const float Share = smoothstep(0.0, 0.6, 1.0 - Distance / Pusher.Radius);
        if (Share > Most)
        {
            Most = Share;
            Push.Way = Away * (Share / max(Distance, 1e-3));
            Push.Height = Pusher.Place.z;
            Push.Radius = Pusher.Radius;
        }
    }
    Constants.Now[GetPushIndex(Constants.Cells, Cell)] = Push;
    InterlockedMax(MostPush, uint(ceil(length(Push.Way) * 1000.0)));
    InterlockedMax(MostChange, uint(ceil(length(Push.Way - Before) * 1000.0)));
    GroupMemoryBarrierWithGroupSync();
    if (Local == 0)
    {
        GetPushSquares(Constants.Now, Constants.Cells)[Group.y * (Constants.Cells / PushSquare) + Group.x] = float2(MostPush, MostChange) / 1000.0;
    }
}
