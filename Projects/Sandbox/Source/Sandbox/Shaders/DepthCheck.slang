// Checks that a post process finds the scene where it is, and paints each pixel by the answer

import PostProcess;

// A surface: which way it faces, and how far it is from the eye along that
struct FDepthCheckPlane
{
    float3 Normal;
    float Distance;
};

// The camera as its components say, and the surfaces it sees
struct FDepthCheckParameters
{
    // Where the eye is, and half the height that it sees a centimeter in front of it, for a picture wider than tall
    float3 Eye;
    float HalfHeight;

    // Which way it looks, and 1 without perspective
    float3 Forward;
    uint Flat;

    // Which way is up for it, and how far from the surfaces a place may be, in centimeters
    float3 Up;
    float Allowed;

    // The surfaces
    FDepthCheckPlane Planes[3];
};

[[vk::push_constant]]
ConstantBuffer<FPostProcessConstants<FDepthCheckParameters>> Constants;

// Right, by surface, and where the scene has nothing
static const float3 Right[3] = {float3(0.0, 0.3, 0.0), float3(0.0, 0.6, 0.0), float3(0.0, 0.9, 0.0)};
static const float3 Nothing = float3(0.0, 0.0, 0.6);

// The pass has no scene; its functions say so
static const float3 Blind = float3(0.5, 0.5, 0.5);

// Wrong: on no surface, elsewhere in the world, at another distance, or seen at another pixel; and scene where none may be
static const float3 OffSurface = float3(1.0, 0.0, 0.0);
static const float3 OffWorld = float3(1.0, 0.5, 0.0);
static const float3 OffDistance = float3(1.0, 1.0, 0.0);
static const float3 OffPixel = float3(0.6, 0.0, 1.0);
static const float3 WrongScene = float3(1.0, 0.0, 0.6);

// The side of the blocks that the picture's left half reads at once, in pixels
static const float Block = 8.0;

// One triangle that covers the picture
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// Whether Place, seen from the eye, is on the surface Index
bool IsOnSurface(float3 Place, uint Index)
{
    const FDepthCheckPlane Plane = Constants.Own.Planes[Index];
    return abs(dot(Place, Plane.Normal) - Plane.Distance) <= Constants.Own.Allowed;
}

// The surface that Place, seen from the eye, is on; 3 for none
uint FindSurface(float3 Place)
{
    for (uint Index = 0; Index < 3; ++Index)
    {
        if (IsOnSurface(Place, Index))
        {
            return Index;
        }
    }
    return 3;
}

// How many pixels to the side of Coordinate the camera sees Place
float GetPixelsAside(float3 Place, float2 Coordinate)
{
    const FDepthCheckParameters Own = Constants.Own;
    const float2 Size = Constants.Input.Size;
    const float HalfHeight = Own.HalfHeight * (Own.Flat != 0 ? 1.0 : dot(Place, Own.Forward));
    const float2 Seen = float2(dot(Place, cross(Own.Up, Own.Forward)) * Size.y / Size.x, -dot(Place, Own.Up)) / HalfHeight;
    const float2 Aside = abs((Seen * 0.5 + 0.5 - Coordinate) * Size);
    return max(Aside.x, Aside.y);
}

// What the pass that asked for depth finds at Coordinate
float3 Check(float2 Coordinate)
{
    const FPostProcessInput Input = Constants.Input;
    if (!HasScene(Input))
    {
        return WrongScene;
    }
    const float3 Place = ReadPositionFromEye(Input, Coordinate);
    const float Distance = ReadDistance(Input, Coordinate);
    if (ShowsNothing(Input, Coordinate))
    {
        return Distance == NothingDistance && length(Place) > NothingDistance * 0.999 ? Nothing : WrongScene;
    }
    const uint Surface = FindSurface(Place);
    if (Surface == 3)
    {
        return OffSurface;
    }
    if (!IsOnSurface(ReadWorldPosition(Input, Coordinate) - Constants.Own.Eye, Surface))
    {
        return OffWorld;
    }
    if (abs(dot(Place, Constants.Own.Forward) - Distance) > Constants.Own.Allowed)
    {
        return OffDistance;
    }

    // The place is that of the nearest pixel of the depth image, so at most half of one aside
    return GetPixelsAside(Place, Coordinate) <= 0.55 ? Right[Surface] : OffPixel;
}

// The left half reads as a picture with fewer pixels would: at places between the pixels of the depth image
[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    const float2 Size = Constants.Input.Size;
    const float2 Pixel = Input.Position.xy;
    const float2 Middle = min((floor(Pixel / Block) + 0.5) * Block, Size - 0.5);
    return float4(Check((Pixel.x < Size.x * 0.5 ? Middle : Pixel) / Size), 1.0);
}

// The pass that did not ask for depth: a gray strip along the top when it has none, over the picture so far
[shader("fragment")]
float4 BlindMain(FScreenOutput Input) : SV_Target
{
    const float2 Coordinate = Input.TextureCoordinate;
    if (Coordinate.y > 0.1)
    {
        return ReadPicture(Constants.Input, Coordinate);
    }
    const bool bBlind = !HasScene(Constants.Input) && ReadDepth(Constants.Input, float2(0.5)) == 0.0
        && ShowsNothing(Constants.Input, float2(0.5)) && ReadDistance(Constants.Input, float2(0.5)) == NothingDistance
        && all(ReadPositionFromEye(Constants.Input, float2(0.5)) == 0.0)
        && all(ReadWorldPosition(Constants.Input, float2(0.5)) == 0.0);
    return float4(bBlind ? Blind : WrongScene, 1.0);
}
