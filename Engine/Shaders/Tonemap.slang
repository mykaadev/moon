// The lit scene to display colors: exposure, then a tonemapper that rolls bright light off to
// white, drawn over what the target holds where the scene has something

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
};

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

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    const float4 Scene = Textures[NonUniformResourceIndex(Constants.Texture)].SampleLevel(Input.TextureCoordinate, 0.0);
    const float3 Exposed = Scene.rgb * Constants.Exposure.Scale;
    const float3 Display = Constants.Tonemapper == 0 ? AgX(Exposed) : PbrNeutral(Exposed);
    return float4(Display, Scene.a);
}
