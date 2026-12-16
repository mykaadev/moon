// What several of the renderer's shaders share: the texture arrays, the view's exposure, brightness,
// matrices given by their columns, and the triangle that covers a whole image
module Common;

// Every loaded texture, by its index, clamped at its edges
[[vk::binding(0, 0)]]
public Sampler2D Textures[];

// Every loaded texture, by its index, repeated past its edges
[[vk::binding(1, 0)]]
public Sampler2D WrappedTextures[];

// Every depth image, by its index, read compared with a depth
[[vk::binding(2, 0)]]
public Sampler2DShadow DepthMaps[];

// A view's exposure, kept in GPU memory from frame to frame
public struct FExposure
{
    // The exposure value it was set from
    public float Ev100;

    // Scene luminance in nits times this is what the tonemapper reads
    public float Exposure;

    // The new exposure over the one the scene was drawn with
    public float Scale;

    // 1 once measured
    public float Measured;
};

public static const float Pi = 3.14159265;

// Middle gray: a base color, and where exposure places a scene's average brightness
public static const float MiddleGray = 0.18;

// At exposure value EV100 the brightest luminance kept is this times 2^EV100 nits
public static const float ExposureCalibration = 1.2;

// The brightness of a linear color
public float Luminance(float3 Color)
{
    return dot(Color, float3(0.2126, 0.7152, 0.0722));
}

// Point moved by the matrix given by its columns
public float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}

// How much nearer a line or the grid is taken to be when it is compared with the scene, so that one on a
// surface stays whole: a share of its depth with perspective, about a centimeter without
public static const float ShapeSlack = 1e-3;
public static const float ShapeSlackFlat = 5e-7;

// 1 where a point of depth Depth is at least as near as the scene at Place, from 0 to 1 over the scene's
// depth image, with Slack to spare; 0 where the scene hides it
public float SceneShows(uint DepthTexture, float2 Place, float Depth, float Slack)
{
    return DepthMaps[NonUniformResourceIndex(DepthTexture)].SampleCmpLevelZero(Place, Depth + Slack);
}

// A corner of the triangle that covers the image drawn into
public struct FScreenOutput
{
    public float4 Position : SV_Position;
    public float2 TextureCoordinate : TEXCOORD0;
};

// Corner Vertex, 0 to 2, of the triangle that covers the image drawn into
public FScreenOutput ScreenTriangle(uint Vertex)
{
    FScreenOutput Output;
    const float2 Corner = float2((Vertex << 1) & 2, Vertex & 2);
    Output.Position = float4(Corner * 2.0 - 1.0, 0.0, 1.0);
    Output.TextureCoordinate = Corner;
    return Output;
}

// A packed color as display values, red in the lowest byte and opacity in the highest
public float4 UnpackColor(uint Color)
{
    return float4(Color & 255, (Color >> 8) & 255, (Color >> 16) & 255, Color >> 24) / 255.0;
}

// Display values as linear light
public float3 DisplayToLinear(float3 Color)
{
    return lerp(pow((Color + 0.055) / 1.055, 2.4), Color / 12.92, step(Color, 0.04045));
}
