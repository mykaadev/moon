// 2D sprite, shape and line vertices: color plus a texture index; index 0 is white

import Bumps;
import Common;
import FlatFog;
import Tonemappers;

struct FSpriteConstants
{
    // Pixels to clip space: the scale, then the offset
    float2 Scale;
    float2 Offset;

    // The fog over what is drawn, for FragmentInFog
    float3 FogColor;
    float Fog;

    // The picture of the light on what is drawn, among all textures; 0 for what shows as it is
    uint Light;
    uint FogLooks;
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

// The same behind fog. An own entry, so that a scene without fog pays nothing for it
[shader("fragment")]
float4 FragmentInFog(FVertexOutput Input) : SV_Target
{
    float4 Color = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate) * Input.Color;
    const float4 Light = Textures[Constants.Light].SampleLevel(Input.Place, 0.0);
    Color.rgb = ShowInFog(Color.rgb, Light, Constants.FogColor, Constants.Fog, Constants.FogLooks);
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
    const float2 Bump = Textures[NonUniformResourceIndex(Input.NormalMap)].Sample(Input.TextureCoordinate).rg;
    return float4(Input.NormalMap != 0 ? GetTilt(Bump, AcrossX, AcrossY) : float2(0.0), 0.0, Coverage);
}

// The tilt, over that of what is behind it
[shader("fragment")]
float4 FragmentBumps(FVertexOutput Input) : SV_Target
{
    return GetBump(Input);
}

// The way the surface faces in the colors of a normal map
[shader("fragment")]
float4 FragmentNormals(FVertexOutput Input) : SV_Target
{
    const float4 Bump = GetBump(Input);
    return float4(ShowTilt(Bump.xy), Bump.w);
}
