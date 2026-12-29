// Lines, points and billboards in a 3D scene, drawn over the tonemapped image

import Common;
import DebugDraw;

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
    nointerpolation uint Type : TYPE;

    // Where it is on the shape, in pixels: from the start along a line, or from the middle of a point, then across
    noperspective float2 Pixel : PIXEL;

    // How long a line is and half its width, in pixels; then how long the head of an arrow is, how far it goes to each side and how
    // round its corners are
    nointerpolation float2 Extent : EXTENT;
    nointerpolation float3 Head : HEAD;
};

// The most of an arrow that its head takes. The head of a short arrow is smaller
static const float LongestHead = 0.55;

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
    Output.Type = Shape.Type;
    Output.Pixel = float2(0.0, 0.0);
    Output.Extent = float2(0.0, 0.0);
    Output.Head = float3(0.0, 0.0, 0.0);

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
        // A dot has room for its smooth edge; a texture fills its square
        const float Half = Shape.Size * 0.5;
        Output.Pixel = Corner * (Shape.Texture != 0 ? Half : Half + 1.0);
        Output.Extent = float2(0.0, Half);
        Output.Position = Start + float4(PixelsToClip(Output.Pixel, Start.w), 0.0, 0.0);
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

    // Widened across its direction on the screen, with room for a head and a smooth edge
    const float2 StartPixel = Start.xy / Start.w * Constants.ViewportSize * 0.5;
    const float2 EndPixel = End.xy / End.w * Constants.ViewportSize * 0.5;
    const float2 Delta = EndPixel - StartPixel;
    const float Length = length(Delta);
    const float2 Along = Length > 1e-4 ? Delta / Length : float2(1.0, 0.0);
    const float2 Across = float2(-Along.y, Along.x);
    const float Width = max(Shape.Size, 1.0);

    // The head goes where the tip is in front of the eye
    const float3 Sizes = float3(Shape.HeadLength, Shape.HeadWidth * 0.5, Shape.HeadRound) * Width;
    if (Shape.Type == ShapeArrow && EndFront >= 0.0 && Sizes.x > 0.0)
    {
        Output.Head = Sizes * min(1.0, Length * LongestHead / Sizes.x);
    }
    const float Reach = max(Width * 0.5, Output.Head.y + Output.Head.z) + 1.0;
    Output.Extent = float2(Length, Width * 0.5);
    Output.Pixel = float2(Corner.x < 0.0 ? -Reach : Length + Reach, Corner.y * Reach);
    const float4 Point = Corner.x < 0.0 ? Start : End;
    const float2 Offset = Across * Output.Pixel.y + Along * (Corner.x * Reach);
    Output.Position = Point + float4(PixelsToClip(Offset, Point.w), 0.0, 0.0);
    return Output;
}

// How many pixels Pixel is outside of a line Length pixels long that is Half wide to each side; below 0 inside of it
float GetLineDistance(float2 Pixel, float Length, float Half)
{
    return length(Pixel - float2(clamp(Pixel.x, 0.0, Length), 0.0)) - Half;
}

// The same for a triangle whose tip is at Pixel 0, whose other side is Size.y before it and goes Size.x to each side
float GetHeadDistance(float2 Pixel, float2 Size)
{
    const float2 Place = float2(abs(Pixel.y), -Pixel.x);
    const float2 ToSide = Place - Size * saturate(dot(Place, Size) / dot(Size, Size));
    const float2 ToBack = Place - float2(clamp(Place.x, 0.0, Size.x), Size.y);
    const float Inside = min(Place.y * Size.x - Place.x * Size.y, Size.y - Place.y);
    return sqrt(min(dot(ToSide, ToSide), dot(ToBack, ToBack))) * (Inside > 0.0 ? -1.0 : 1.0);
}

// The same for an arrow with the head Head: its length, how far it goes to each side and how round its corners are
float GetArrowDistance(float2 Pixel, float Length, float Half, float3 Head)
{
    if (Head.x <= 0.0 || Head.y <= 0.0)
    {
        return GetLineDistance(Pixel, Length, Half);
    }

    // The shaft ends inside of the head, and is thinner where the head is small
    const float Shaft = GetLineDistance(Pixel, Length - Head.x * 0.7, min(Half, max(Head.y * 0.55, 0.5)));
    return min(Shaft, GetHeadDistance(Pixel - float2(Length, 0.0), Head.yx) - Head.z);
}

[shader("fragment")]
float4 FragmentMain(FVertexOutput Input) : SV_Target
{
    float4 Color = Input.Color;

    // How much of the pixel the shape covers
    float Cover = 1.0;
    if (Input.Texture != 0)
    {
        Color *= Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.TextureCoordinate);
    }
    else if (Input.Type == ShapePoint)
    {
        Cover = saturate(0.5 - (length(Input.Pixel) - Input.Extent.y));
    }
    else if (Input.Type == ShapeArrow)
    {
        Cover = saturate(0.5 - GetArrowDistance(Input.Pixel, Input.Extent.x, Input.Extent.y, Input.Head));
    }
    else if (Input.Type == ShapeLine)
    {
        // Round ends close the corners between lines. Those of see-through lines are flat, as they would show twice where lines meet
        const float2 Pixel = Input.Pixel;
        const float Distance = Color.a >= 1.0 ? GetLineDistance(Pixel, Input.Extent.x, Input.Extent.y)
                                              : max(abs(Pixel.y) - Input.Extent.y, max(-Pixel.x, Pixel.x - Input.Extent.x) - 0.5);
        Cover = saturate(0.5 - Distance);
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
    Color.a *= Cover;
    return float4(Color.rgb * Color.a, Color.a);
}
