// The images that clouds are made of, worked out once. The weather says where there are clouds and how tall they are. Two
// volumes give them their shape: one rounds them into heaps, one frays their edges. All repeat without a seam

import Clouds;
import Common;
import Noise;

struct FCloudNoiseConstants
{
    // How many texels the volume has to each side; 0 for the weather
    uint Size;
};

[[vk::push_constant]]
ConstantBuffer<FCloudNoiseConstants> Constants;

// One triangle that covers the image drawn into
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Value wrapped into 0 to Count - 1
int3 Wrap(int3 Value, int Count)
{
    return ((Value % Count) + Count) % Count;
}

// Smooth noise from 0 to 1 that repeats after Count cells
float RepeatingNoise(float3 Point, int Count)
{
    const int3 Cell = int3(floor(Point));
    const float3 Part = Point - float3(Cell);
    const float3 Share = Part * Part * (3.0 - 2.0 * Part);
    float Sum = 0.0;
    for (int Index = 0; Index < 8; ++Index)
    {
        const int3 Offset = int3(Index & 1, (Index >> 1) & 1, Index >> 2);
        const float3 Weight = lerp(1.0 - Share, Share, float3(Offset));
        Sum += Scatter(Wrap(Cell + Offset, Count)) * Weight.x * Weight.y * Weight.z;
    }
    return Sum;
}

// Round heaps from 0 to 1: 1 at points scattered one to a cell, less away from them. It repeats after Count cells
float RepeatingHeaps(float3 Point, int Count)
{
    const int3 Cell = int3(floor(Point));
    float Nearest = 1.0;
    for (int Index = 0; Index < 27; ++Index)
    {
        const int3 Next = Cell + int3(Index % 3, (Index / 3) % 3, Index / 9) - 1;
        const int3 Seed = Wrap(Next, Count);
        const float3 Middle = float3(Next) + float3(Scatter(Seed), Scatter(Seed + 101), Scatter(Seed + 211));
        const float3 Way = Point - Middle;
        Nearest = min(Nearest, dot(Way, Way));
    }
    return 1.0 - sqrt(Nearest);
}

// Three layers of heaps, each twice as fine, from 0 to 1
float LayeredHeaps(float3 Place, int Count)
{
    return RepeatingHeaps(Place * float(Count), Count) * 0.625 + RepeatingHeaps(Place * float(Count * 2), Count * 2) * 0.25
           + RepeatingHeaps(Place * float(Count * 4), Count * 4) * 0.125;
}

// What a volume holds at Place, each from 0 to 1
float GetVolume(float3 Place)
{
    if (Constants.Size == DetailSize)
    {
        return LayeredHeaps(Place, 3);
    }
    float Smooth = 0.0;
    float Share = 0.53;
    for (int Layer = 0; Layer < 4; ++Layer)
    {
        const int Count = 4 << Layer;
        Smooth += RepeatingNoise(Place * float(Count), Count) * Share;
        Share *= 0.5;
    }
    const float Heaps = LayeredHeaps(Place, 4);
    return saturate(((Smooth - (Heaps - 1.0) * 0.6) / 1.35 - 0.34) / 0.5);
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    if (Constants.Size > 0)
    {
        // One layer in red and the next in green, so one read mixes both
        const float3 Place = FromVolumePixel(Input.Position.xy, Constants.Size);
        return float4(GetVolume(Place), GetVolume(Place + float3(0.0, 0.0, 1.0 / float(Constants.Size))), 0.0, 1.0);
    }

    // The share of clouds evenly from 0 to 1, so a coverage covers as much of the sky as it says, and how tall they are
    const float2 Place = Input.TextureCoordinate;
    float Sum = 0.0;
    float Share = 1.0;
    float Whole = 0.0;
    for (int Layer = 0; Layer < 4; ++Layer)
    {
        const int Count = 18 << Layer;
        Sum += RepeatingNoise(float3(Place * float(Count), 0.5), Count) * Share;
        Whole += Share;
        Share *= 0.6;
    }
    const float Spread = 0.088;
    const float Even = 0.5 + 0.5 * tanh((Sum / Whole - 0.5) / Spread * 0.85);
    const float Tall = RepeatingNoise(float3(Place * 40.0, 7.5), 40);
    return float4(Even, Tall, 0.0, 1.0);
}
