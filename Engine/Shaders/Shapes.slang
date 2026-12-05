// Lines, points and billboards placed in a 3D scene, drawn over the scene's tonemapped image.
// Each shape is one quad that the vertex shader builds from the shape: a line widened across
// the screen, a point as a square of pixels, a billboard as a square facing the eye. A shape
// that tests depth is hidden where the scene's surfaces are nearer

// What a shape is
static const uint ShapeLine = 0;
static const uint ShapePoint = 1;
static const uint ShapeBillboard = 2;

// One shape
struct FShape
{
    // Where it is, relative to the eye; then a line's width or a point's side in pixels, or a billboard's side in centimeters
    float3 From;
    float Size;

    // A line's end, relative to the eye; then its color, eight bits per channel, red lowest
    float3 To;
    uint Color;

    // What it is; a billboard's texture; 1 to draw on top of the scene
    uint Kind;
    uint Texture;
    uint OnTop;
    uint Unused;
};

struct FShapeConstants
{
    // Eye-relative world space to clip space, by column
    float4 ViewProjection[4];

    // Which way is right and up for the eye; the fourth values are unused
    float4 Right;
    float4 Up;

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

// Every loaded texture, by its index
[[vk::binding(0, 0)]]
Sampler2D Textures[];

// Every depth map, by its index, read compared with a depth
[[vk::binding(2, 0)]]
Sampler2DShadow DepthMaps[];

struct FVertexOutput
{
    float4 Position : SV_Position;
    float2 TextureCoordinate : TEXCOORD0;
    nointerpolation float4 Color : COLOR;
    nointerpolation uint Texture : TEXTURE;
    nointerpolation uint OnTop : ONTOP;
};

// Point moved by the matrix given by its columns
float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}

// How far in front of the near plane a clip-space point is: depth is reversed, so the near plane is where z reaches w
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
    static const float2 Corners[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};
    const float2 Corner = Corners[Vertex];

    FVertexOutput Output;
    Output.TextureCoordinate = Corner * float2(0.5, -0.5) + 0.5;
    Output.Color = float4(Shape.Color & 255, (Shape.Color >> 8) & 255, (Shape.Color >> 16) & 255, Shape.Color >> 24) / 255.0;
    Output.Texture = Shape.Texture;
    Output.OnTop = Shape.OnTop;

    if (Shape.Kind == ShapeBillboard)
    {
        // A square facing the eye
        const float3 Place = Shape.From + (Constants.Right.xyz * Corner.x + Constants.Up.xyz * Corner.y) * (Shape.Size * 0.5);
        Output.Position = Transform(Constants.ViewProjection, float4(Place, 1.0));
        return Output;
    }
    float4 Start = Transform(Constants.ViewProjection, float4(Shape.From, 1.0));
    if (Shape.Kind == ShapePoint)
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

    // Widened across its direction on the screen, by half the width each way, and by half a pixel past each end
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
        // Seen where the shape is at least as near as the scene, with a little slack so lines on a surface stay whole:
        // a share of the depth with perspective, about a centimeter without
        const float Depth = Input.Position.z;
        const float Slack = Constants.Orthographic != 0 ? 5e-7 : Depth * 1e-3;
        const float2 Place = (Input.Position.xy - Constants.ViewportPosition) / Constants.ViewportSize;
        Color.a *= DepthMaps[NonUniformResourceIndex(Constants.DepthTexture)].SampleCmpLevelZero(Place, Depth + Slack);
    }
    return float4(Color.rgb * Color.a, Color.a);
}
