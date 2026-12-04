// The brightness probe: reads the scene's light at one pixel and turns it back into nits, for
// the CPU to read once the frame is done

struct FExposure
{
    float Ev100;
    float Exposure;
    float Scale;
    float Measured;
};

struct FProbeResult
{
    // The light in nits per color, and the pixel's coverage
    float4 Light;

    // The exposure the view now has: its exposure value, and what scene light is multiplied by
    float Ev100;
    float Exposure;
    float Unused0;
    float Unused1;
};

struct FProbeConstants
{
    FExposure* Exposure;
    FProbeResult* Result;

    // The scene light image, and the pixel read
    uint Texture;
    uint X;
    uint Y;
};

[[vk::push_constant]]
ConstantBuffer<FProbeConstants> Constants;

// Every loaded texture, by its index
[[vk::binding(0, 0)]]
Sampler2D Textures[];

[shader("compute")]
[numthreads(1, 1, 1)]
void ProbeMain()
{
    const float4 Stored = Textures[NonUniformResourceIndex(Constants.Texture)].Load(int3(Constants.X, Constants.Y, 0));

    // The image holds light times the exposure it was drawn with, the one before this frame's measure
    const float DrawnExposure = max(Constants.Exposure.Exposure / max(Constants.Exposure.Scale, 1e-30), 1e-30);
    Constants.Result.Light = float4(Stored.rgb / DrawnExposure, Stored.a);
    Constants.Result.Ev100 = Constants.Exposure.Ev100;
    Constants.Result.Exposure = Constants.Exposure.Exposure;
    Constants.Result.Unused0 = 0.0;
    Constants.Result.Unused1 = 0.0;
}
