// Smooth random numbers that are the same on every graphics card, for what the shaders make up: the Milky Way and the
// seas of the moon
module Noise;

// A number from 0 to 1 for each corner of a grid of cubes
public float Scatter(int3 Corner)
{
    uint3 Bits = uint3(Corner) * uint3(1597334673u, 3812015801u, 2798796415u);
    uint Mixed = Bits.x ^ Bits.y ^ Bits.z;
    Mixed = (Mixed ^ (Mixed >> 15)) * 2246822519u;
    Mixed = (Mixed ^ (Mixed >> 13)) * 3266489917u;
    return float((Mixed ^ (Mixed >> 16)) >> 8) / 16777216.0;
}

// Smooth noise from 0 to 1
public float Noise(float3 Point)
{
    const int3 Cell = int3(floor(Point));
    const float3 Part = Point - float3(Cell);
    const float3 Share = Part * Part * (3.0 - 2.0 * Part);
    float Sum = 0.0;
    for (int Index = 0; Index < 8; ++Index)
    {
        const int3 Offset = int3(Index & 1, (Index >> 1) & 1, Index >> 2);
        const float3 Weight = lerp(1.0 - Share, Share, float3(Offset));
        Sum += Scatter(Cell + Offset) * Weight.x * Weight.y * Weight.z;
    }
    return Sum;
}

// Layers of noise, each finer and weaker than the one before, and turned, so the grid does not show
public float Layers(float3 Point, int Count)
{
    float Sum = 0.0;
    float Whole = 0.0;
    float Share = 1.0;
    for (int Layer = 0; Layer < Count; ++Layer)
    {
        Sum += Noise(Point) * Share;
        Whole += Share;
        Share *= 0.55;
        Point = float3(0.8 * Point.y + 0.6 * Point.z, -0.8 * Point.x + 0.36 * Point.y - 0.48 * Point.z,
                       -0.6 * Point.x - 0.48 * Point.y + 0.64 * Point.z) * 2.03 + 17.0;
    }
    return Sum / Whole;
}
