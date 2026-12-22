// Lines, points and billboards in a 3D scene, drawn over the tonemapped image

import Common;

// What a shape is
static const uint ShapeLine = 0;
static const uint ShapePoint = 1;
static const uint ShapeBillboard = 2;

// One shape
struct FShape
{
    // Where it is relative to the eye, then a line's width, point side or billboard side
    float3 From;
    float Size;

    // A line's end, relative to the eye; then its color, eight bits per channel, red lowest
    float3 To;
    uint Color;

    // What it is; a billboard's texture; 1 to draw on top of the scene
    uint Type;
    uint Texture;
    uint OnTop;
    uint Unused;
};

struct FShapeConstants
{
    // Eye-relative world space to clip space, by column
    float4 ViewProjection[4];

    // Which way is right and up for the eye, and how far the depth image is drawn aside, as a share of the picture
    float3 Right;
    float ShiftX;
    float3 Up;
    float ShiftY;

    // The shapes
    FShape* Shapes;

    // The part of the target the scene covers, in pixels
    float2 ViewportPosition;
    float2 ViewportSize;

    // The scene's depth image, and 1 for a view without perspective
    uint DepthTexture;
    uint Orthographic;
};

[[vk::push_constant]]
ConstantBuffer<FShapeConstants> Constants;

struct FVertexOutput
{
    float4 Position : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
    nointerpolation float4 Color : COLOR;
    nointerpolation uint Texture : TEXTURE;
    nointerpolation uint OnTop : ONTOP;
};

// How far in front of the near plane a clip-space point is
float InFront(float4 Clip)
{
    return Clip.w - Clip.z;
}

// A clip-space offset of Pixels pixels at a point whose w is W
float2 PixelsToClip(float2 Pixels, float W)
{
    return Pixels * 2.0 / Constants.ViewportSize * W;
}

[shader("vertex")]
FVertexOutput VertexMain(uint Vertex : SV_VertexID, uint Index : SV_InstanceID)
{
    const FShape Shape = Constants.Shapes[Index];

    // Two triangles over the corners: along the shape from -1 to 1, then across it
    static const float2 Corners[6] = {
        float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1),
    };
    const float2 Corner = Corners[Vertex];

    FVertexOutput Output;
    Output.TextureCoordinate = Corner * float2(0.5, -0.5) + 0.5;
    const uint Color = Shape.Color;
    Output.Color = float4(Color & 255, (Color >> 8) & 255, (Color >> 16) & 255, Color >> 24) / 255.0;
    Output.Texture = Shape.Texture;
    Output.OnTop = Shape.OnTop;

    if (Shape.Type == ShapeBillboard)
    {
        // A square facing the eye
        const float3 Across = Constants.Right * Corner.x + Constants.Up * Corner.y;
        const float3 Place = Shape.From + Across * (Shape.Size * 0.5);
        Output.Position = Transform(Constants.ViewProjection, float4(Place, 1.0));
        return Output;
    }
    float4 Start = Transform(Constants.ViewProjection, float4(Shape.From, 1.0));
    if (Shape.Type == ShapePoint)
    {
        Output.Position = Start + float4(PixelsToClip(Corner * (Shape.Size * 0.5), Start.w), 0.0, 0.0);
        return Output;
    }

    // A line is cut where it passes the near plane; a line wholly behind it gives a quad with no area
    float4 End = Transform(Constants.ViewProjection, float4(Shape.To, 1.0));
    const float StartFront = InFront(Start);
    const float EndFront = InFront(End);
    if (StartFront < 0.0 && EndFront < 0.0)
    {
        Output.Position = float4(0.0, 0.0, 0.0, 0.0);
        return Output;
    }
    if (StartFront < 0.0)
    {
        Start = lerp(Start, End, StartFront / (StartFront - EndFront));
    }
    else if (EndFront < 0.0)
    {
        End = lerp(End, Start, EndFront / (EndFront - StartFront));
    }

    // Widened across its direction on the screen, by half the width each way
    const float2 StartPixel = Start.xy / Start.w * Constants.ViewportSize * 0.5;
    const float2 EndPixel = End.xy / End.w * Constants.ViewportSize * 0.5;
    const float2 Delta = EndPixel - StartPixel;
    const float2 Along = dot(Delta, Delta) > 1e-8 ? normalize(Delta) : float2(1.0, 0.0);
    const float2 Across = float2(-Along.y, Along.x);
    const float4 Point = Corner.x < 0.0 ? Start : End;
    const float2 Offset = Across * (Corner.y * max(Shape.Size, 1.0) * 0.5) + Along * (Corner.x * 0.5);
    Output.Position = Point + float4(PixelsToClip(Offset, Point.w), 0.0, 0.0);
    return Output;
}

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    float4 Color = Input.Color;
    if (Input.Texture != 0)
    {
        Color *= Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate);
    }
    if (Input.OnTop == 0)
    {
        // Seen where the shape is at least as near as the scene
        const float Depth = Input.Position.z;
        const float Slack = Constants.Orthographic != 0 ? ShapeSlackFlat : Depth * ShapeSlack;
        const float2 Place = (Input.Position.xy - Constants.ViewportPosition) / Constants.ViewportSize;
        const float2 Shift = float2(Constants.ShiftX, Constants.ShiftY);
        Color.a *= SceneShows(Constants.DepthTexture, Place + Shift, Depth, Slack);
    }
    return float4(Color.rgb * Color.a, Color.a);
}
