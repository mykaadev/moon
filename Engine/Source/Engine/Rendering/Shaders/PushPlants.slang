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
};

[[vk::push_constant]]
ConstantBuffer<FPushConstants> Constants;

[shader("compute")]
[numthreads(8, 8, 1)]
void PushMain(uint3 Thread : SV_DispatchThreadID)
{
    const int2 Cell = Constants.First + int2(Thread.xy);
    FPush Push = {};
    if (Constants.Last != nullptr && HoldsPush(Constants.LastFirst, Cell))
    {
        Push = Constants.Last[GetPushIndex(Cell)];
        Push.Way *= Constants.Kept;
    }

    // Whatever pushes hardest wins, so grass still lies the way it was walked over once that is past
    const float2 Middle = (float2(Cell) + 0.5) * PushCellSize;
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
    Constants.Now[GetPushIndex(Cell)] = Push;
}
