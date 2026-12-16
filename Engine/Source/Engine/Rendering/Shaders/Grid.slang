// The grid on a plane of the world, drawn over the scene's tonemapped image to the horizon: each
// pixel finds where its line of sight meets the plane and how much of the lines it sees there. It is
// hidden where the scene's surfaces are nearer

import Common;
import GridPattern;

struct FGridConstants
{
    // Where the middle of the picture looks, along the plane's two sides and up from it; then the eye's height above it
    float3 Forward;
    float Height;

    // The way from the picture's middle to its right edge, a centimeter in front of the eye or, without
    // perspective, anywhere; then the lines' color, eight bits per channel, red lowest
    float3 Right;
    uint Color;

    // The same to its top edge; then the color of the line along the plane's first side, through the origin
    float3 Up;
    uint ColorX;

    // The eye's place inside the largest square, and from the origin, along the plane's two sides
    float2 Place;
    float2 FromOrigin;

    // The part of the target the scene covers, in pixels
    float2 ViewportPosition;
    float2 ViewportSize;

    // The depth a centimeter in front of the eye or, without perspective, the plane's
    float Depth;

    // The color of the line along the plane's second side, through the origin
    uint ColorY;

    // The scene's depth image, and 1 for a view without perspective
    uint DepthTexture;
    uint Orthographic;

    // The least width of a line, in pixels
    float Least;
};

[[vk::push_constant]]
ConstantBuffer<FGridConstants> Constants;

// The width of the lines through the origin, in centimeters
static const float AxisWidth = 2.0;

// A pixel that covers more than this many centimeters is so near the horizon that the lines through the origin end
static const float AxisEnd = 2000.0;

// One triangle that covers the scene's part of the target
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// A packed color as display values
float4 Unpack(uint Color)
{
    return float4(Color & 255, (Color >> 8) & 255, (Color >> 16) & 255, Color >> 24) / 255.0;
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    // With perspective the lines of sight part at the eye; without it they are all along Forward
    const bool Flat = Constants.Orthographic != 0;
    const float2 Corner = (Input.TextureCoordinate * 2.0 - 1.0) * float2(1.0, -1.0);
    const float3 Offset = Constants.Right * Corner.x + Constants.Up * Corner.y;
    const float3 Ray = Constants.Forward + (Flat ? float3(0.0) : Offset);
    const float3 Start = float3(0.0, 0.0, Constants.Height) + (Flat ? Offset : float3(0.0));

    // How far along the line of sight the plane is; a line that never meets it shows nothing
    const float Along = -Start.z / Ray.z;
    if (abs(Ray.z) < 1e-7 || Along <= 0.0)
    {
        discard;
    }
    const float2 Way = Start.xy + Ray.xy * Along;

    // How many centimeters of the plane the pixel covers, worked out, as neighbor pixels differ too much at the horizon
    const float Reach = Flat ? 1.0 : Along;
    const float2 Slope = Ray.xy / Ray.z;
    const float2 Across = (Constants.Right.xy - Slope * Constants.Right.z) * (Reach * 2.0 / Constants.ViewportSize.x);
    const float2 Down = (Constants.Up.xy - Slope * Constants.Up.z) * (Reach * 2.0 / Constants.ViewportSize.y);
    const float2 Pixel = max(sqrt(Across * Across + Down * Down), 1e-6);

    // The squares, then the two lines through the origin over them
    float4 Color = Unpack(Constants.Color);
    Color.a *= GridCover(Constants.Place + Way, Pixel, Constants.Least, Flat);
    const float2 FromOrigin = Constants.FromOrigin + Way;
    const float4 AxisColors[2] = { Unpack(Constants.ColorY), Unpack(Constants.ColorX) };
    for (int Side = 0; Side < 2; ++Side)
    {
        const float Width = max(Flat ? 0.0 : AxisWidth, Pixel[Side] * Constants.Least);
        const float Cover = LineCover(FromOrigin[Side], Width, Pixel[Side]) * saturate(2.0 - Pixel[Side] * 2.0 / AxisEnd);
        Color = lerp(Color, AxisColors[Side], Cover);
    }

    // Seen where the plane is at least as near as the scene
    const float Depth = Flat ? Constants.Depth : Constants.Depth / Along;
    const float2 Place = (Input.Position.xy - Constants.ViewportPosition) / Constants.ViewportSize;
    Color.a *= SceneShows(Constants.DepthTexture, Place, Depth, Flat ? ShapeSlackFlat : Depth * ShapeSlack);
    return float4(Color.rgb * Color.a, Color.a);
}
