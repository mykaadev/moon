// Turns the lit scene into display colors, drawn over the target

import Common;
import Tonemappers;

struct FTonemapConstants
{
    FExposure* Exposure;

    // The scene's image
    uint Texture;

    // 0 for AgX, 1 for PBR Neutral
    uint Tonemapper;

    // The bloom image, 0 for none; how many images were added into it; the share mixed in
    uint Bloom;
    uint BloomLevels;
    float BloomIntensity;

    // How the image is shown, one of the Show values
    uint ViewMode;
};

// The lit scene, exposed and tonemapped
static const uint ShowLit = 0;

// Each pixel's brightness in stops from middle gray, as a fixed ramp of colors
static const uint ShowFalseColor = 1;

// Linear colors as they are, only encoded for the display
static const uint ShowRaw = 2;

// Colors already in display space, such as the layers of Complexity added up
static const uint ShowDisplay = 3;

[[vk::push_constant]]
ConstantBuffer<FTonemapConstants> Constants;

// One triangle that covers the viewport
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// False-color ramp in display colors, darkest first: below -5 stops, each stop to +5, above
static const float3 FalseColors[13] = {
    float3(0x1E, 0x0B, 0x2E) / 255.0,
    float3(0x4B, 0x1D, 0x78) / 255.0,
    float3(0x2E, 0x3B, 0xB5) / 255.0,
    float3(0x2F, 0x78, 0xDE) / 255.0,
    float3(0x2A, 0xB0, 0xC8) / 255.0,
    float3(0x6F, 0x8F, 0x86) / 255.0,
    float3(0x4C, 0xB8, 0x48) / 255.0,
    float3(0xE8, 0x8E, 0xB0) / 255.0,
    float3(0xE6, 0xD0, 0x4A) / 255.0,
    float3(0xF2, 0x89, 0x2A) / 255.0,
    float3(0xDE, 0x3A, 0x2E) / 255.0,
    float3(0xFF, 0x9E, 0x9E) / 255.0,
    float3(0xFF, 0xFF, 0xFF) / 255.0,
};

// The output is premultiplied: the target keeps (1 - alpha) and the color is added
[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    const float4 Scene = Textures[NonUniformResourceIndex(Constants.Texture)].SampleLevel(Input.TextureCoordinate, 0.0);
    if (Constants.ViewMode == ShowFalseColor)
    {
        if (Scene.a < 0.5)
        {
            return float4(0.0);
        }
        const float Stops = log2(max(Luminance(Scene.rgb * Constants.Exposure.Scale), 1e-10) / MiddleGray);
        const int Band = int(clamp(floor(Stops + 0.5), -6.0, 6.0));
        return float4(FalseColors[Band + 6], 1.0);
    }
    if (Constants.ViewMode == ShowRaw)
    {
        return Scene.a < 0.5 ? float4(0.0) : float4(ToDisplay(Scene.rgb), 1.0);
    }
    if (Constants.ViewMode == ShowDisplay)
    {
        return Scene.a < 0.5 ? float4(0.0) : float4(saturate(Scene.rgb), 1.0);
    }

    // A pixel on the edge of nothing holds the light of the part that is covered
    const float Cover = saturate(Scene.a);
    float3 Light = Scene.rgb / (Cover > 0.0 ? Cover : 1.0);
    if (Constants.Bloom != 0)
    {
        const float3 Summed = Textures[NonUniformResourceIndex(Constants.Bloom)]
                                  .SampleLevel(Input.TextureCoordinate, 0.0)
                                  .rgb;
        const float3 Glow = Summed / float(max(Constants.BloomLevels, 1u));
        Light = lerp(Light, Glow, Constants.BloomIntensity);
    }
    const float3 Exposed = Light * Constants.Exposure.Scale;
    const float3 Display = ToPicture(Exposed, Constants.Tonemapper);
    if (Cover <= 0.0)
    {
        // Where the scene has nothing, only the glow is added, less what black maps to
        const float3 Black = ToPicture(float3(0.0), Constants.Tonemapper);
        return float4(max(Display - Black, 0.0), 0.0);
    }
    return float4(Display * Cover, Cover);
}
