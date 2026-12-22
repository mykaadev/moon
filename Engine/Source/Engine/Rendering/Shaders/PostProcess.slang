// What a module's post process imports: the picture so far, the triangle that covers it, and Common
module PostProcess;

__exported import Common;

// How far away what is shown is where the scene has nothing, in centimeters
public static const float NothingDistance = 1e9;

// The scene's depth image and what turns it into places. Read it with the functions below
public struct FPostProcessScene
{
    // Where the middle of the picture looks, and the depth image: 1 near, toward 0 far away, 0 where nothing is
    public float3 Forward;
    public uint Depth;

    // The ways from the picture's middle to its right and top edge, a centimeter in front of the eye; how far the near
    // plane is from the eye; and for a view without perspective half of how deep it reaches, else 0
    public float3 Right;
    public float NearClip;
    public float3 Up;
    public float OrthographicDepth;

    // Where the eye is in the world
    public float3 Eye;
    uint Unused;

    // The depth image's size, in pixels, and how far it is drawn aside, as a share of its size
    public float2 DepthSize;
    public float2 Shift;
};

// What every post process reads first: the picture the passes before it made
public struct FPostProcessInput
{
    // The picture's texture: display colors premultiplied by opacity, which is 0 where the scene has nothing
    public uint Texture;

    // The frame's number, for patterns that change from frame to frame
    public uint Frame;

    // The picture's size, in pixels
    public float2 Size;

    // The scene, for a pass that registered with bReadsDepth; else null
    public FPostProcessScene* Scene;
    uint2 Unused;
};

// A post process's push constants: the input, then the struct of its own that Gather filled, at most 96 bytes
public struct FPostProcessConstants<Parameters>
{
    public FPostProcessInput Input;
    public Parameters Own;
};

// The picture at Coordinate, from 0 to 1 across and down
public float4 ReadPicture(FPostProcessInput Input, float2 Coordinate)
{
    return Textures[NonUniformResourceIndex(Input.Texture)].SampleLevel(Coordinate, 0.0);
}

// The picture at the pixel Pixel, counted from the top-left corner
public float4 ReadPixel(FPostProcessInput Input, int2 Pixel)
{
    const int2 Last = int2(max(Input.Size, float2(1.0))) - 1;
    return ReadPicture(Input, (float2(clamp(Pixel, int2(0), Last)) + 0.5) / max(Input.Size, float2(1.0)));
}

// Whether the pass can read the scene: true when it registered with bReadsDepth
public bool HasScene(FPostProcessInput Input)
{
    return Input.Scene != nullptr;
}

// The pixel of the depth image that shows what the picture has at Coordinate. Smooth edges draw each frame a part of a
// pixel aside, and the depth image keeps that while the picture does not
int2 GetDepthPixel(FPostProcessScene Scene, float2 Coordinate)
{
    return clamp(int2(floor((Coordinate + Scene.Shift) * Scene.DepthSize)), int2(0), int2(Scene.DepthSize) - 1);
}

// What a pixel of the depth image holds
float LoadDepth(FPostProcessScene Scene, int2 Pixel)
{
    return DepthMaps[NonUniformResourceIndex(Scene.Depth)].Load(int3(Pixel, 0));
}

// How far in front of the eye a depth is, in centimeters
float GetDistance(FPostProcessScene Scene, float Depth)
{
    if (Depth <= 0.0)
    {
        return NothingDistance;
    }
    return Scene.OrthographicDepth > 0.0 ? Scene.OrthographicDepth * (1.0 - 2.0 * Depth) : Scene.NearClip / Depth;
}

// The scene's depth at Coordinate, from 0 to 1 across and down, as the depth image holds it: 1 near, toward 0 far away.
// It is 0 where the scene has nothing, and for a pass that does not read depth
public float ReadDepth(FPostProcessInput Input, float2 Coordinate)
{
    if (!HasScene(Input))
    {
        return 0.0;
    }
    const FPostProcessScene Scene = *Input.Scene;
    return LoadDepth(Scene, GetDepthPixel(Scene, Coordinate));
}

// Whether the scene has nothing at Coordinate: only the sky or the background
public bool ShowsNothing(FPostProcessInput Input, float2 Coordinate)
{
    return ReadDepth(Input, Coordinate) <= 0.0;
}

// How far in front of the eye the scene is at Coordinate, in centimeters, straight ahead: the same all over a wall that
// faces the camera. NothingDistance where the scene has nothing
public float ReadDistance(FPostProcessInput Input, float2 Coordinate)
{
    if (!HasScene(Input))
    {
        return NothingDistance;
    }
    const FPostProcessScene Scene = *Input.Scene;
    return GetDistance(Scene, LoadDepth(Scene, GetDepthPixel(Scene, Coordinate)));
}

// Where what the picture shows at Coordinate is, seen from the eye, in centimeters along the world's axes. Its length is
// how far away it is. This stays exact far from the world's origin. Where the scene has nothing, it is very far away
public float3 ReadPositionFromEye(FPostProcessInput Input, float2 Coordinate)
{
    if (!HasScene(Input))
    {
        return float3(0.0);
    }

    // The point that the depth's own pixel shows, so it lies on the surface and not beside it
    const FPostProcessScene Scene = *Input.Scene;
    const int2 Pixel = GetDepthPixel(Scene, Coordinate);
    const float2 Place = ((float2(Pixel) + 0.5) / Scene.DepthSize - Scene.Shift) * 2.0 - 1.0;
    const float Distance = GetDistance(Scene, LoadDepth(Scene, Pixel));
    const float3 Aside = Scene.Right * Place.x - Scene.Up * Place.y;
    return Scene.Forward * Distance + Aside * (Scene.OrthographicDepth > 0.0 ? 1.0 : Distance);
}

// Where what the picture shows at Coordinate is in the world, in centimeters. Ten kilometers from the world's origin it
// is exact to a millimeter; for what needs no world position, ReadPositionFromEye is more exact
public float3 ReadWorldPosition(FPostProcessInput Input, float2 Coordinate)
{
    return HasScene(Input) ? Input.Scene.Eye + ReadPositionFromEye(Input, Coordinate) : float3(0.0);
}
