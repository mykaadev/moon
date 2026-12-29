// The water of a 2D scene, over a copy of what is drawn behind it. Cut through, seen from the side, its waves are its edge; seen from above,
// they tilt its surface

import Common;
import FlatFog;
import Tonemappers;
import Waves;

struct FFlatWaterConstants
{
    // Pixels to clip space: the scale, then the offset
    float2 Scale;
    float2 Offset;

    // The fog over it, as ShowInFog takes it
    float3 FogColor;
    float Fog;

    // The color of deep water, and what the water looks like
    float3 Color;
    float Clearness;
    float WaveHeight;
    float WaveLength;
    float Flow;
    float Foam;

    // The picture of the light, or 0, and that of what is behind the water, among all textures
    uint Light;
    uint FogLooks;
    uint Behind;
    float Time;
    uint bCut;
};

[[vk::push_constant]]
ConstantBuffer<FFlatWaterConstants> Constants;

struct FVertexInput
{
    float2 Position : POSITION;
    float2 Along : TEXCOORD0;
    float4 Color : COLOR;
    // The low and the high half of the depth
    uint2 Depth : TEXTURE;
};

struct FVertexOutput
{
    float4 Position : SV_Position;

    // Where it is on the water, in centimeters; it flows along Y
    float2 Along : TEXCOORD0;

    // How deep it is, in centimeters, and how steep it falls
    float Depth : TEXCOORD1;
    float Falls : TEXCOORD2;

    // Where it is on the picture of the light
    float2 Place : TEXCOORD3;
};

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input)
{
    FVertexOutput Output;
    Output.Position = float4(Input.Position * Constants.Scale + Constants.Offset, 0.0, 1.0);
    Output.Along = Input.Along;
    Output.Depth = asfloat(Input.Depth.x | (Input.Depth.y << 16));
    Output.Falls = Input.Color.r;
    Output.Place = Output.Position.xy * 0.5 + 0.5;
    return Output;
}

// How the place on the water changes from pixel to pixel
struct FPixelStep
{
    // How far it goes for one pixel to the right and one down, in centimeters
    float2 AcrossX;
    float2 AcrossY;

    // How wide a pixel is, in centimeters
    float Size;
};

FPixelStep GetStep(FVertexOutput Input)
{
    FPixelStep Step;
    Step.AcrossX = ddx(Input.Along);
    Step.AcrossY = ddy(Input.Along);
    Step.Size = max(max(length(Step.AcrossX), length(Step.AcrossY)), 1e-3);
    return Step;
}

// How fast the waves with Slope rise to the right and down on the picture
float2 GetRise(float2 Slope, FPixelStep Step)
{
    return float2(dot(Slope, Step.AcrossX), dot(Slope, Step.AcrossY)) / Step.Size;
}

FWaterLook GetLook()
{
    FWaterLook Look;
    Look.WaveHeight = Constants.WaveHeight;
    Look.WaveLength = Constants.WaveLength;
    Look.Flow = Constants.Flow;
    Look.Foam = Constants.Foam;
    return Look;
}

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    const bool bCut = Constants.bCut != 0;
    const FWaterLook Look = GetLook();
    const FPixelStep Step = GetStep(Input);

    // Only the large waves bend what is behind: the small ones would tear it into pieces
    static const uint LargeWaves = 3;
    static const float SmallWaves = 0.3;
    const FWaves Waves = GetWaves(Look, Input.Along, max(Step.Size, Constants.WaveLength * SmallWaves), Constants.Time, LargeWaves);
    float Deep = Input.Depth;
    float Cover = 1.0;
    float Rays = 0.0;
    if (bCut)
    {
        // The waves lift the edge, and what they do to the light above falls down through the water
        static const uint EdgeWaves = 7;
        const FWaves Edge = GetWaves(Look, float2(0.0, Input.Along.y), Step.Size, Constants.Time, EdgeWaves);
        Deep += Edge.Height * Constants.WaveHeight;
        Cover = saturate(Deep / Step.Size + 0.5);
        Rays = Edge.Height;
    }
    Deep = max(Deep, 0.0);

    // What is behind lies that far behind at most, in centimeters, and the picture of it reaches that many pixels beside the water
    static const float MostBent = 50.0;
    static const float FarthestBend = 60.0;
    const float2 Bend = clamp(GetRise(Waves.Slope, Step) * (min(Deep, MostBent) / Step.Size), -FarthestBend, FarthestBend);
    const Sampler2D Picture = Textures[NonUniformResourceIndex(Constants.Behind)];
    float2 PictureSize;
    Picture.GetDimensions(PictureSize.x, PictureSize.y);
    const float3 Behind = DisplayToLinear(Picture.SampleLevel(clamp(Input.Position.xy + Bend, 0.5, PictureSize - 0.5) / PictureSize, 0.0).rgb);

    // Seen from the side one looks through some water everywhere, and through more of it farther down. The ground of a shore seen from above
    // goes down slowly
    const float Thick = bCut ? Constants.Clearness * 0.25 + Deep * 0.7 : Deep * 0.5;
    const float3 Color = Constants.Color;
    const float3 Lacks = 1.0 - Color / max(max(Color.r, max(Color.g, Color.b)), 1e-3);
    const float3 Through = exp(-Thick * (0.8 + 2.2 * Lacks) / Constants.Clearness);

    // The light that falls on it gets weaker with the depth
    float4 Light = 1.0;
    if (Constants.Light != 0)
    {
        Light = Textures[Constants.Light].SampleLevel(Input.Place, 0.0);
    }
    const bool bUnlit = (Constants.FogLooks & UnlitBit) != 0;
    const float3 Falling = bUnlit ? float3(1.0) : Light.rgb;
    const float Fades = bCut ? exp(-Deep / (4.0 * Constants.Clearness)) : 1.0;
    const float Shine = bCut ? max(1.0 + Rays * 0.8 * exp(-Deep / Constants.Clearness), 0.0) : max(1.0 + Waves.Height * 0.5, 0.0);
    float3 Body = Color * (1.0 - Through) * (Fades * Shine);

    // Foam in finer lumps than in 3D, as one is near a 2D scene, with gaps where it falls. The edge of a cut has a bright line, where the
    // surface catches the light
    static const float FinerFoam = 4.0;
    static const float MostFalling = 0.56;
    FWaterLook Fine = Look;
    Fine.Flow *= FinerFoam;
    const float Foam = GetFoam(Fine, Waves, Input.Along * FinerFoam, Deep, 1.0 - Input.Falls * MostFalling, Constants.Time);
    float White = Foam * Foam * 0.8;
    if (bCut)
    {
        White = max(White, saturate(2.5 - Deep / Step.Size) * 0.45);
    }
    Body = lerp(Body, float3(0.9), White);

    // The picture behind is in the light and the fog already
    const float InFog = 1.0 - exp(-Constants.Fog * Light.a);
    const float3 Fog = Constants.FogColor * ((Constants.FogLooks & GlowsBit) != 0 ? Light.rgb : float3(1.0));
    const float3 Shown = lerp(Body * Falling, Fog * saturate(1.0 - Through * (1.0 - White)), InFog) + Behind * Through * (1.0 - White);
    return float4(ShowLight(Shown), Cover);
}

// How the waves tilt the surface seen from above, over the bumps behind it, for the lights of the scene
[shader("fragment")]
float4 FragmentBumps(FVertexOutput Input) : SV_Target
{
    // The waves of water are flat, so what they do to the light is shown larger than it is
    static const float Larger = 5.0;
    const FPixelStep Step = GetStep(Input);
    const FWaves Waves = GetWaves(GetLook(), Input.Along, Step.Size, Constants.Time);
    const float2 Tilt = -GetRise(Waves.Slope, Step) * Larger;
    const float Cover = 1.0 - exp(-max(Input.Depth, 0.0) * 0.5 / Constants.Clearness);
    return float4(Tilt / sqrt(1.0 + dot(Tilt, Tilt)), 0.0, Cover);
}
