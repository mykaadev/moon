// The depth pyramid that occlusion culling tests against: each level halves the one below, keeping
// the farthest depth of each block of two by two. Depth is reversed, so the farthest is the smallest.
// The first level reads the depth image, each next one the level before it; a level's last texel
// covers what is left at an odd edge

struct FHzbConstants
{
    // The pyramid, all its levels one after another
    float* Pyramid;

    // The size of what is read, and of the level written
    uint2 SourceSize;
    uint2 TargetSize;

    // Where the level read and the level written start in Pyramid
    uint SourceStart;
    uint TargetStart;

    // The depth image read for the first level; 0 to read the level before
    uint DepthTexture;
    uint FromDepth;
};

[[vk::push_constant]]
ConstantBuffer<FHzbConstants> Constants;

// Every depth image, by its index
[[vk::binding(2, 0)]]
Sampler2DShadow DepthMaps[];

// The depth read at Texel, clamped inside what is read
float ReadDepth(uint2 Texel)
{
    const uint2 Clamped = min(Texel, Constants.SourceSize - 1);
    if (Constants.FromDepth != 0)
    {
        return DepthMaps[NonUniformResourceIndex(Constants.DepthTexture)].Load(int3(int2(Clamped), 0));
    }
    return Constants.Pyramid[Constants.SourceStart + Clamped.y * Constants.SourceSize.x + Clamped.x];
}

[shader("compute")]
[numthreads(8, 8, 1)]
void HzbMain(uint3 Thread : SV_DispatchThreadID)
{
    if (any(Thread.xy >= Constants.TargetSize))
    {
        return;
    }
    const uint2 Source = Thread.xy * 2;
    const float Farthest = min(min(ReadDepth(Source), ReadDepth(Source + uint2(1, 0))),
                               min(ReadDepth(Source + uint2(0, 1)), ReadDepth(Source + uint2(1, 1))));
    Constants.Pyramid[Constants.TargetStart + Thread.y * Constants.TargetSize.x + Thread.x] = Farthest;
}
