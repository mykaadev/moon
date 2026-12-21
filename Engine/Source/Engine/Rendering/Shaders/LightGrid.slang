// The grid that tells which point and spot lights reach a place in the view

// A point or spot light, placed relative to the eye
struct FLight
{
    // Where it is, and how far it reaches in centimeters
    float3 Position;
    float Range;

    // The direction it shines along, and the cosine of the angle from it where its light ends
    float3 Direction;
    float CosOuter;

    // Its brightness along its axis in candela times color, and its full-light cosine
    float3 Intensity;
    float CosInner;
};

// Cells over the picture and into its depth, each naming the lights that reach it
struct FLightGrid
{
    // The rows X, Y and W of the matrix from eye-relative world space to clip space
    float4 ClipX;
    float4 ClipY;
    float4 ClipW;

    // Which way the eye looks; the slice of a depth is SliceOffset plus SliceScale times it
    float3 Forward;
    float SliceScale;
    float SliceOffset;

    // 1 when the slices follow the log2 of the depth
    uint LogSlices;

    // How many lights the view has; with none the addresses below are 0
    uint LightCount;

    // The most lights one cell names
    uint MaxCellLights;

    // How many cells there are
    uint Columns;
    uint Rows;
    uint Slices;

    // Nothing before this slice is lit
    float LowestSlice;

    // The view's lights, nearest the eye first
    FLight* Lights;

    // By cell: where its run of Names starts, and how many lights it has
    uint2* Cells;

    // The lights of every cell, each an index into Lights, in rising order
    uint* Names;
    uint2 Unused0;
};

// The lights that reach the seen point Position, relative to the eye: the first in Names, and how many
uint2 FindLights(FLightGrid Grid, float3 Position)
{
    if (Grid.LightCount == 0)
    {
        return uint2(0);
    }
    const float Depth = dot(Position, Grid.Forward);
    const float Along = Grid.LogSlices != 0 ? log2(max(Depth, 1e-4)) : Depth;
    const float Slice = Along * Grid.SliceScale + Grid.SliceOffset;
    if (Slice < Grid.LowestSlice || Slice >= float(Grid.Slices))
    {
        return uint2(0);
    }
    const float4 Point = float4(Position, 1.0);
    const float2 Clip = float2(dot(Grid.ClipX, Point), dot(Grid.ClipY, Point)) / dot(Grid.ClipW, Point);
    const float2 Count = float2(Grid.Columns, Grid.Rows);
    const uint2 Place = uint2(clamp((Clip * 0.5 + 0.5) * Count, float2(0.0), Count - 1.0));
    return Grid.Cells[(uint(max(Slice, 0.0)) * Grid.Rows + Place.y) * Grid.Columns + Place.x];
}

// Light Index of the run that FindLights gave
FLight GetLight(FLightGrid Grid, uint2 Found, uint Index)
{
    return Grid.Lights[Grid.Names[Found.x + Index]];
}
