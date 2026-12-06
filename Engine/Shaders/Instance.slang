// One placed mesh run as the scene's shaders read it, 128 bytes each
module Instance;

// The bits of an instance's flags: it casts the sun's shadows, its transform mirrors it, it moved this step
public static const uint InstanceCastsShadows = 1;
public static const uint InstanceMirrored = 2;
public static const uint InstanceMoved = 4;

// A visible list holds each instance's index in its low bits and its level of detail above them
public static const uint VisibleLodShift = 29;
public static const uint VisibleIndexMask = (1u << VisibleLodShift) - 1;

// One placed mesh run: where it is, its material and what changes it
public struct FInstance
{
    // Mesh to world space, by column, relative to the eye
    public float4 World[4];

    // Multiplies the material's base color
    public float3 Tint;

    // Multiplies the light the material gives off
    public float EmissiveScale;

    // The sphere around it in the world: center and radius
    public float4 Sphere;

    // Its material's slot in the material buffer
    public uint Material;

    // Which cell of the material's numbered images it shows
    public uint Cell;

    // InstanceCastsShadows, InstanceMirrored and InstanceMoved
    public uint Flags;

    // Its draw among the scene's
    public uint Batch;

    // The number its caller gave it, which lasts from frame to frame
    public uint Id;

    // Pads the instance to 128 bytes
    public uint Unused0;
    public uint Unused1;
    public uint Unused2;
};

// Point moved by the matrix given by its columns
public float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}
