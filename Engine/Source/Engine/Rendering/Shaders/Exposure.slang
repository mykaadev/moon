// Exposure: measures the scene's average brightness and moves the exposure toward it

import Common;

struct FExposureConstants
{
    FExposure* Exposure;

    // The scene's image
    uint Texture;

    // Seconds since the last frame
    float DeltaTime;

    // The exposure value when not automatic, and the change on top in either case
    float ManualEv100;
    float Compensation;

    // 1 to measure
    uint Automatic;

    // The range automatic exposure stays in
    float MinimumEv100;
    float MaximumEv100;

    // How fast it follows, per second
    float Speed;
};

[[vk::push_constant]]
ConstantBuffer<FExposureConstants> Constants;

// Threads in the group, and points measured across and down
static const uint Threads = 256;
static const uint GridSize = 32;

groupshared float Sums[Threads];
groupshared float Counts[Threads];

[shader("compute")]
[numthreads(256, 1, 1)]
void MeasureMain(uint Thread : SV_GroupIndex)
{
    // Each thread reads four points of a 32 by 32 grid, only where the scene has something
    const float Previous = max(Constants.Exposure.Exposure, 1e-30);
    float Sum = 0.0;
    float Count = 0.0;
    for (uint Sample = 0; Sample < 4; ++Sample)
    {
        const uint Index = Thread * 4 + Sample;
        const float2 Point = (float2(Index % GridSize, Index / GridSize) + 0.5) / float(GridSize);
        const float4 Color = Textures[NonUniformResourceIndex(Constants.Texture)].SampleLevel(Point, 0.0);
        if (Color.a > 0.5)
        {
            const float Weight = saturate(2.0 - Color.a);
            Sum += log2(max(Luminance(Color.rgb) / Previous, 1e-4)) * Weight;
            Count += Weight;
        }
    }
    Sums[Thread] = Sum;
    Counts[Thread] = Count;
    GroupMemoryBarrierWithGroupSync();
    for (uint Stride = Threads / 2; Stride > 0; Stride >>= 1)
    {
        if (Thread < Stride)
        {
            Sums[Thread] += Sums[Thread + Stride];
            Counts[Thread] += Counts[Thread + Stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (Thread != 0)
    {
        return;
    }

    const bool bMeasured = Constants.Exposure.Measured > 0.5;
    float Ev100 = Constants.ManualEv100;
    if (Constants.Automatic != 0)
    {
        // The exposure value that shows the average luminance as middle gray
        float Target = bMeasured ? Constants.Exposure.Ev100 : Constants.ManualEv100;
        if (Counts[0] > 0.0)
        {
            // How the exposure places an average luminance L on middle gray at EV
            Target = log2(exp2(Sums[0] / Counts[0]) / (ExposureCalibration * MiddleGray));
        }
        Target = clamp(Target, Constants.MinimumEv100, Constants.MaximumEv100);
        const float Follow = 1.0 - exp(-Constants.DeltaTime * Constants.Speed);
        Ev100 = bMeasured ? lerp(Constants.Exposure.Ev100, Target, Follow) : Target;
    }
    const float Exposure = 1.0 / (ExposureCalibration * exp2(Ev100 - Constants.Compensation));
    Constants.Exposure.Scale = Exposure / Previous;
    Constants.Exposure.Exposure = Exposure;
    Constants.Exposure.Ev100 = Ev100;
    Constants.Exposure.Measured = 1.0;
}
