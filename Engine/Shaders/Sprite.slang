// Sprites, shapes and lines in 2D: each vertex carries its color and the index of its texture
// among all the loaded ones; index 0 is plain white, for shapes

struct FSpriteConstants
{
    // Pixels to clip space: the scale, then the offset
    float2 Scale;
    float2 Offset;
};

[[vk::push_constant]]
ConstantBuffer<FSpriteConstants> Constants;

// Every loaded texture, by its index
[[vk::binding(0, 0)]]
Sampler2D Textures[];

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

// Only the vertex color, where the texture is not see-through: added layer over layer, it counts
// how many sprites cover each pixel
[shader("fragment")]
float4 FragmentLayers(FVertexOutput Input) : SV_Target
{
    const float Coverage = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate).a;
    return float4(Input.Color.rgb, Input.Color.a * Coverage);
}
