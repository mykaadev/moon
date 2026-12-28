// The brightness probe: reads the scene's light at one pixel back into nits for the CPU

import Common;
import Tonemappers;

struct FProbeResult
{
    // The light in nits per color, and the pixel's coverage
    float4 Light;

    // The exposure the view now has: its exposure value, and what scene light is multiplied by
    float Ev100;
    float Exposure;
    float Unused0;
    float Unused1;

    // The pixel as the picture shows it, and what this frame alone saw at its place in it, before its edges were smoothed
    float4 Shown;
    float4 Seen;
};

struct FProbeConstants
{
    FExposure* Exposure;
    FProbeResult* Result;

    // The scene light image, and the pixel read
    uint Texture;
    uint X;
    uint Y;

    // 0 for AgX, 1 for PBR Neutral
    uint Tonemapper;
};

[[vk::push_constant]]
ConstantBuffer<FProbeConstants> Constants;

// The light of Stored as the picture shows it, without its bloom, and how much of the pixel the scene covers
float4 GetShown(float4 Stored)
{
    const float Cover = saturate(Stored.a);
    const float3 Light = Stored.rgb / (Cover > 0.0 ? Cover : 1.0);
    return float4(ToPicture(Light * Constants.Exposure.Scale, Constants.Tonemapper), Cover);
}

// Keeps the light that this frame saw, as smoothing and particles change the image after it. ProbeMain makes it a color
[shader("compute")]
[numthreads(1, 1, 1)]
void SeenMain()
{
    Constants.Result.Seen = Textures[NonUniformResourceIndex(Constants.Texture)].Load(int3(Constants.X, Constants.Y, 0));
}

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
    Constants.Result.Shown = GetShown(Stored);
    Constants.Result.Seen = GetShown(Constants.Result.Seen);
}
