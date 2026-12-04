// Exposure: measures the average brightness of the scene's image and moves the exposure toward
// it over time, or holds a set exposure value. Writes how much the tonemapper scales the image

struct FExposure
{
    float Ev100;
    float Exposure;
    float Scale;
    float Measured;
};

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

// Every loaded texture, by its index
[[vk::binding(0, 0)]]
Sampler2D Textures[];

static const uint Threads = 256;

// Where automatic exposure puts the scene's average brightness
static const float MiddleGray = 0.18;
static const uint GridSize = 32;

groupshared float Sums[Threads];
groupshared float Counts[Threads];

[shader("compute")]
[numthreads(256, 1, 1)]
void MeasureMain(uint Thread : SV_GroupIndex)
{
    // Each thread reads four points of a 32 by 32 grid; only where the scene has something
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
            const float Luminance = dot(Color.rgb, float3(0.2126, 0.7152, 0.0722)) / Previous;
            Sum += log2(max(Luminance, 1e-4));
            Count += 1.0;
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
            // With the exposure below, an average luminance L lands on middle gray at EV = log2(L / (1.2 * 0.18)).
            // A light meter reads 0.79 stops higher, log2(L * 100 / 12.5): it places the average at 0.104
            Target = log2(exp2(Sums[0] / Counts[0]) / (1.2 * MiddleGray));
        }
        Target = clamp(Target, Constants.MinimumEv100, Constants.MaximumEv100);
        Ev100 = bMeasured ? lerp(Constants.Exposure.Ev100, Target, 1.0 - exp(-Constants.DeltaTime * Constants.Speed)) : Target;
    }
    const float Exposure = 1.0 / (1.2 * exp2(Ev100 - Constants.Compensation));
    Constants.Exposure.Scale = Exposure / Previous;
    Constants.Exposure.Exposure = Exposure;
    Constants.Exposure.Ev100 = Ev100;
    Constants.Exposure.Measured = 1.0;
}
