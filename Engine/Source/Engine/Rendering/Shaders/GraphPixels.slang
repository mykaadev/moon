// Which pixels of a view show materials made of nodes, sorted by the material's shader, and the light of each
module GraphPixels;

// The most shaders of graphs at once, counted from 1; 0 is a material without a graph
public static const uint MaxGraphs = 256;

// Each group of threads lights this many pixels. The groups run in rows, because a graphics card limits how many can be
// side by side, and a large picture needs more
public static const uint GraphGroupSize = 64;
public static const uint GraphRowGroups = 1024;

// Memory that holds this, then the place of each such pixel, then three numbers for each pixel of the picture
public struct FGraphPixels
{
    // How many groups of threads each shader runs: three numbers and one unused
    public uint4* Dispatches;

    // By shader: how many pixels show it, where the first of them is, and where the last one placed ends
    public uint Counts[MaxGraphs];
    public uint Firsts[MaxGraphs];
    public uint Ends[MaxGraphs];
};

// The places of the sorted pixels, each as PackPlace gives it
public uint* GetPlaces(FGraphPixels* Pixels)
{
    return (uint*)(Pixels + 1);
}

// The light of the pixel at Place of a picture Size large
public uint* GetPixelLight(FGraphPixels* Pixels, uint2 Place, float2 Size)
{
    const uint2 Whole = uint2(Size);
    return GetPlaces(Pixels) + Whole.x * Whole.y + (Place.y * Whole.x + Place.x) * 3;
}

// A pixel's place as one number
public uint PackPlace(uint2 Place)
{
    return Place.x | (Place.y << 16);
}

public uint2 UnpackPlace(uint Packed)
{
    return uint2(Packed & 0xFFFF, Packed >> 16);
}

// Keeps Light and Velocity in the three numbers of a pixel, as exact as the images that they end in
public void WritePixelLight(uint* Numbers, float3 Light, float2 Velocity)
{
    Numbers[0] = f32tof16(Light.x) | (f32tof16(Light.y) << 16);
    Numbers[1] = f32tof16(Light.z);
    Numbers[2] = f32tof16(Velocity.x) | (f32tof16(Velocity.y) << 16);
}

public void ReadPixelLight(uint* Numbers, out float3 Light, out float2 Velocity)
{
    const uint First = Numbers[0];
    const uint Moved = Numbers[2];
    Light = float3(f16tof32(First & 0xFFFF), f16tof32(First >> 16), f16tof32(Numbers[1]));
    Velocity = float2(f16tof32(Moved & 0xFFFF), f16tof32(Moved >> 16));
}
