// What a module's post process imports: the picture so far, the triangle that covers it, and Common
module PostProcess;

__exported import Common;

// What every post process reads first: the picture the passes before it made
public struct FPostProcessInput
{
    // The picture's texture: display colors premultiplied by opacity, which is 0 where the scene has nothing
    public uint Texture;

    // The frame's number, for patterns that change from frame to frame
    public uint Frame;

    // The picture's size, in pixels
    public float2 Size;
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
