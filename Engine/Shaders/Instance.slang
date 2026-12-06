// One placed mesh run as the scene's shaders read it, 128 bytes each
module Instance;

// The bits of an instance's flags: it casts the sun's shadows, it moved this step
public static const uint InstanceCastsShadows = 1;
public static const uint InstanceMoved = 2;

// One placed mesh run: where it is and how its surface looks
public struct FInstance
{
    // Mesh to world space, by column, relative to the eye
    public float4 World[4];

    // Linear base color and opacity
    public float4 BaseColor;

    // Light the surface gives off itself, in nits
    public float3 Emissive;

    // InstanceCastsShadows and InstanceMoved
    public uint Flags;

    // The sphere around it in the world: center and radius
    public float4 Sphere;

    // Metalness in the low 16 bits and roughness in the high 16, each from 0 to 65535
    public uint Material;

    // The base color texture's index; 0 is plain white
    public uint Texture;

    // Its draw among the scene's
    public uint Batch;

    // The number its caller gave it, which lasts from frame to frame
    public uint Id;

    // Its metalness, from 0 to 1
    public float GetMetallic()
    {
        return float(Material & 0xFFFF) / 65535.0;
    }

    // Its roughness, from 0 to 1
    public float GetRoughness()
    {
        return float(Material >> 16) / 65535.0;
    }
};

// Point moved by the matrix given by its columns
public float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}
