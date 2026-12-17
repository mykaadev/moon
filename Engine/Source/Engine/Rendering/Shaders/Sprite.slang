// 2D sprite, shape and line vertices: color plus a texture index; index 0 is white

import Common;

struct FSpriteConstants
{
    // Pixels to clip space: the scale, then the offset
    float2 Scale;
    float2 Offset;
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
    nointerpolation uint Texture : TEXTURE;
};

[shader("vertex")]
FVertexOutput VertexMain(FVertexInput Input)
{
    FVertexOutput Output;
    Output.Position = float4(Input.Position * Constants.Scale + Constants.Offset, 0.0, 1.0);
    Output.TextureCoordinate = Input.TextureCoordinate;
    Output.Color = Input.Color;
    Output.Texture = Input.Texture;
    return Output;
}

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    return Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate) * Input.Color;
}

// Draws only the vertex color for opaque texels
[shader("fragment")]
float4 FragmentLayers(FVertexOutput Input) : SV_Target
{
    const float Coverage = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate).a;
    return float4(Input.Color.rgb, Input.Color.a * Coverage);
}
