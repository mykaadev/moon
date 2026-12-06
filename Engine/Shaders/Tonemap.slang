// The lit scene to display colors: a share of the bloom mixed in, exposure, then a tonemapper
// that rolls bright light off to white. Drawn over what the target holds: where the scene has
// nothing, only the glow is added. The false-color view draws each pixel's stops from middle
// gray instead, and the raw views show the colors they drew as they are

struct FExposure
{
    float Ev100;
    float Exposure;
    float Scale;
    float Measured;
};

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

// Every loaded texture, by its index
[[vk::binding(0, 0)]]
Sampler2D Textures[];

struct FVertexOutput
{
    float4 Position : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
};

// One triangle that covers the viewport
[shader("vertex")]
FVertexOutput VertexMain(uint Vertex : SV_VertexID)
{
    FVertexOutput Output;
    const float2 Corner = float2((Vertex << 1) & 2, Vertex & 2);
    Output.Position = float4(Corner * 2.0 - 1.0, 0.0, 1.0);
    Output.TextureCoordinate = Corner;
    return Output;
}

static const float3 LuminanceWeights = float3(0.2126, 0.7152, 0.0722);

// Display encoding of a linear color
float3 ToDisplay(float3 Color)
{
    Color = saturate(Color);
    return lerp(1.055 * pow(Color, 1.0 / 2.4) - 0.055, Color * 12.92, step(Color, 0.0031308));
}

// AgX: colors are first pulled toward gray so that bright saturated light fades to white, then
// encoded in a log range of 16.5 stops around middle gray, then shaped by an S curve that
// gives display values, then given back some of their saturation
float3 AgX(float3 Color)
{
    const float Inset = 0.2;
    Color = max(Color, 0.0);
    Color = lerp(Color, float3(dot(Color, LuminanceWeights)), Inset);

    const float MinimumEv = -12.47;
    const float MaximumEv = 4.03;
    const float3 Encoded = saturate((log2(max(Color, 1e-10)) - MinimumEv) / (MaximumEv - MinimumEv));

    // A sigmoid through the middle gray point: x^c / (x^c + k (1 - x)^c), with k so middle gray
    // (0.18, at 10 stops up the range) lands on its display value
    const float Contrast = 2.3;
    const float GrayIn = (log2(0.18) - MinimumEv) / (MaximumEv - MinimumEv);
    const float GrayOut = 0.46;
    const float K = pow(GrayIn, Contrast) * (1.0 - GrayOut) / (GrayOut * pow(1.0 - GrayIn, Contrast));
    const float3 Rising = pow(Encoded, Contrast);
    float3 Display = Rising / (Rising + K * pow(1.0 - Encoded, Contrast));

    const float Outset = 0.12;
    const float Gray = dot(Display, LuminanceWeights);
    Display = Gray + (Display - Gray) * (1.0 + Outset);
    return saturate(Display);
}

// Khronos PBR Neutral: colors stay as they are up to a point, then the brightest channel rolls
// off toward white, desaturating as it goes
float3 PbrNeutral(float3 Color)
{
    const float StartCompression = 0.8 - 0.04;
    const float Desaturation = 0.15;
    const float Lowest = min(Color.r, min(Color.g, Color.b));
    const float Offset = Lowest < 0.08 ? Lowest - 6.25 * Lowest * Lowest : 0.04;
    Color -= Offset;
    const float Peak = max(Color.r, max(Color.g, Color.b));
    if (Peak < StartCompression)
    {
        return ToDisplay(Color);
    }
    const float Range = 1.0 - StartCompression;
    const float NewPeak = 1.0 - Range * Range / (Peak + Range - StartCompression);
    Color *= NewPeak / Peak;
    const float Fade = 1.0 - 1.0 / (Desaturation * (Peak - NewPeak) + 1.0);
    return ToDisplay(lerp(Color, float3(NewPeak), Fade));
}

// The false-color ramp in display colors, darkest first: one color below -5 stops, one per whole
// stop from -5 to +5, one above. The engine's legend shows the same colors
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

// Middle gray, as exposed scene light
static const float MiddleGray = 0.18;

// The output is premultiplied: the target keeps (1 - alpha) of what it holds, and the color is added
[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    const float4 Scene = Textures[NonUniformResourceIndex(Constants.Texture)].SampleLevel(Input.TextureCoordinate, 0.0);
    if (Constants.ViewMode == ShowFalseColor)
    {
        if (Scene.a < 0.5)
        {
            return float4(0.0);
        }
        const float Luminance = dot(Scene.rgb * Constants.Exposure.Scale, LuminanceWeights);
        const float Stops = log2(max(Luminance, 1e-10) / MiddleGray);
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
    float3 Light = Scene.rgb;
    if (Constants.Bloom != 0)
    {
        const float3 Glow = Textures[NonUniformResourceIndex(Constants.Bloom)].SampleLevel(Input.TextureCoordinate, 0.0).rgb / float(max(Constants.BloomLevels, 1u));
        Light = lerp(Light, Glow, Constants.BloomIntensity);
    }
    const float3 Exposed = Light * Constants.Exposure.Scale;
    const float3 Display = Constants.Tonemapper == 0 ? AgX(Exposed) : PbrNeutral(Exposed);
    if (Scene.a < 0.5)
    {
        // Where the scene has nothing, only the glow is added, less what black maps to
        const float3 Black = Constants.Tonemapper == 0 ? AgX(float3(0.0)) : PbrNeutral(float3(0.0));
        return float4(max(Display - Black, 0.0), 0.0);
    }
    return float4(Display, 1.0);
}
