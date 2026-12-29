// 2D sprite, shape and line vertices: color plus a texture index; index 0 is white

import Common;
import Tonemappers;

struct FSpriteConstants
{
    // Pixels to clip space: the scale, then the offset
    float2 Scale;
    float2 Offset;

    // The picture of the light on what is drawn, among all textures; 0 for what shows as it is
    uint Light;
};

[[vk::push_constant]]
ConstantBuffer<FSpriteConstants> Constants;

struct FVertexInput
{
    float2 Position : POSITION;
    float2 TextureCoordinate : TEXCOORD0;
    float4 Color : COLOR;
    uint Texture : TEXTURE;
};

struct FVertexOutput
{
    float4 Position : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
    float4 Color : COLOR;

    // Where it is on the picture of the light
    float2 Place : TEXCOORD1;
    nointerpolation uint Texture : TEXTURE;
};

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input)
{
    FVertexOutput Output;
    Output.Position = float4(Input.Position * Constants.Scale + Constants.Offset, 0.0, 1.0);
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Color = Input.Color;
    Output.Place = Output.Position.xy * 0.5 + 0.5;
    Output.Texture = Input.Texture;
    return Output;
}

// Display values of a surface as they look under Light, where 1 leaves them as they are. What is too bright to show turns pale
float3 LightUp(float3 Color, float3 Light)
{
    float3 Lit = DisplayToLinear(Color) * Light;
    const float Brightest = max(Lit.r, max(Lit.g, Lit.b));
    if (Brightest > 1.0)
    {
        Lit = lerp(Lit / Brightest, float3(1.0), 0.6 * (1.0 - 1.0 / Brightest));
    }
    return ToDisplay(Lit);
}

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    float4 Color = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate) * Input.Color;
    if (Constants.Light != 0)
    {
        Color.rgb = LightUp(Color.rgb, Textures[Constants.Light].SampleLevel(Input.Place, 0.0).rgb);
    }
    return Color;
}

// Draws only the vertex color for opaque texels
[shader("fragment")]
float4 FragmentLayers(FVertexOutput Input) : SV_Target
{
    const float Coverage = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate).a;
    return float4(Input.Color.rgb, Input.Color.a * Coverage);
}
