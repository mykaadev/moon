// Bloom: the scene's light spread by a chain of half-size images, only moved never added

import Common;

struct FBloomConstants
{
    // Pixels of the image read, as a share of its size
    float2 SourceTexel;

    // The image read
    uint Source;

    // 1 for the first step down, which reads the scene and damps single bright pixels
    uint First;
};

[[vk::push_constant]]
ConstantBuffer<FBloomConstants> Constants;

// One triangle that covers the image drawn into
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// The source's light Offset pixels from Point, with anything not a finite positive number dropped
float3 Read(float2 Point, float2 Offset)
{
    const float2 Place = Point + Offset * Constants.SourceTexel;
    const float3 Color = Textures[NonUniformResourceIndex(Constants.Source)].SampleLevel(Place, 0.0).rgb;
    return any(isnan(Color)) ? float3(0.0) : clamp(Color, 0.0, 60000.0);
}

// Averages four samples, each weighted down by brightness
float3 DampedAverage(float3 A, float3 B, float3 C, float3 D)
{
    const float WeightA = 1.0 / (1.0 + Luminance(A));
    const float WeightB = 1.0 / (1.0 + Luminance(B));
    const float WeightC = 1.0 / (1.0 + Luminance(C));
    const float WeightD = 1.0 / (1.0 + Luminance(D));
    return (A * WeightA + B * WeightB + C * WeightC + D * WeightD) / (WeightA + WeightB + WeightC + WeightD);
}

// Half the size: 13 samples in five overlapping squares of four
[shader("fragment")]
float4 DownsampleMain(FScreenOutput Input) : SV_Target
{
    const float2 Point = Input.TextureCoordinate;
    const float3 A = Read(Point, float2(-2.0, -2.0));
    const float3 B = Read(Point, float2(0.0, -2.0));
    const float3 C = Read(Point, float2(2.0, -2.0));
    const float3 D = Read(Point, float2(-2.0, 0.0));
    const float3 E = Read(Point, float2(0.0, 0.0));
    const float3 F = Read(Point, float2(2.0, 0.0));
    const float3 G = Read(Point, float2(-2.0, 2.0));
    const float3 H = Read(Point, float2(0.0, 2.0));
    const float3 I = Read(Point, float2(2.0, 2.0));
    const float3 J = Read(Point, float2(-1.0, -1.0));
    const float3 K = Read(Point, float2(1.0, -1.0));
    const float3 L = Read(Point, float2(-1.0, 1.0));
    const float3 M = Read(Point, float2(1.0, 1.0));
    if (Constants.First != 0)
    {
        const float3 Middle = DampedAverage(J, K, L, M);
        const float3 Corners = DampedAverage(A, B, D, E) + DampedAverage(B, C, E, F)
                               + DampedAverage(D, E, G, H) + DampedAverage(E, F, H, I);
        return float4(Middle * 0.5 + Corners * 0.125, 1.0);
    }
    const float3 Color = E * 0.125 + (A + C + G + I) * 0.03125 + (B + D + F + H) * 0.0625 + (J + K + L + M) * 0.125;
    return float4(Color, 1.0);
}

// Twice the size: a 3 by 3 tent of the smaller image, added to what the larger one holds
[shader("fragment")]
float4 UpsampleMain(FScreenOutput Input) : SV_Target
{
    const float2 Point = Input.TextureCoordinate;
    float3 Color = Read(Point, float2(0.0, 0.0)) * 4.0;
    Color += (Read(Point, float2(-1.0, 0.0)) + Read(Point, float2(1.0, 0.0))
              + Read(Point, float2(0.0, -1.0)) + Read(Point, float2(0.0, 1.0)))
             * 2.0;
    Color += Read(Point, float2(-1.0, -1.0)) + Read(Point, float2(1.0, -1.0))
             + Read(Point, float2(-1.0, 1.0)) + Read(Point, float2(1.0, 1.0));
    return float4(Color / 16.0, 1.0);
}
