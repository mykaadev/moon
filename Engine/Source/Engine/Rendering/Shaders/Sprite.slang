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
    // The texture and the one that holds its bumps, 0 for none
    uint2 Textures : TEXTURE;
};

struct FVertexOutput
{
    float4 Position : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
    float4 Color : COLOR;

    // Where it is on the picture of the light
    float2 Place : TEXCOORD1;
    nointerpolation uint Texture : TEXTURE;
    nointerpolation uint NormalMap : NORMALMAP;
};

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input)
{
    FVertexOutput Output;
    Output.Position = float4(Input.Position * Constants.Scale + Constants.Offset, 0.0, 1.0);
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Color = Input.Color;
    Output.Place = Output.Position.xy * 0.5 + 0.5;
    Output.Texture = Input.Textures.x;
    Output.NormalMap = Input.Textures.y;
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

// How far the surface tilts to the right and down on the picture, and in the last value how much of it covers what is behind
float4 GetBump(FVertexOutput Input)
{
    const float2 AcrossX = ddx(Input.TextureCoordinate);
    const float2 AcrossY = ddy(Input.TextureCoordinate);
    const float Coverage = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate).a * Input.Color.a;
    const float2 Bump = Textures[NonUniformResourceIndex(Input.NormalMap)].Sample(Input.TextureCoordinate).rg * 2.0 - 1.0;
    const float Facing = AcrossX.x * AcrossY.y - AcrossX.y * AcrossY.x;
    if (Input.NormalMap == 0 || Facing == 0.0)
    {
        return float4(0.0, 0.0, 0.0, Coverage);
    }

    // The ways that the right and the bottom of the texture show on the picture, so a turned or mirrored sprite tilts as it shows
    const float2 Right = normalize(float2(AcrossY.y, -AcrossX.y) * sign(Facing));
    const float2 Down = normalize(float2(-AcrossY.x, AcrossX.x) * sign(Facing));
    return float4(Right * Bump.x - Down * Bump.y, 0.0, Coverage);
}

// The tilt, over that of what is behind it
[shader("fragment")]
float4 FragmentBumps(FVertexOutput Input) : SV_Target
{
    return GetBump(Input);
}

// The way the surface faces in the colors of a normal map: red to the right, green up and blue to the front
[shader("fragment")]
float4 FragmentNormals(FVertexOutput Input) : SV_Target
{
    const float4 Bump = GetBump(Input);
    const float3 Normal = float3(Bump.x, -Bump.y, sqrt(saturate(1.0 - dot(Bump.xy, Bump.xy))));
    return float4(Normal * 0.5 + 0.5, Bump.w);
}
