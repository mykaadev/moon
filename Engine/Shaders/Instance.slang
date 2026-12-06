// Placed meshes as the scene's shaders read them: a primitive per placed mesh, 96 bytes, and a
// section per run of its triangles, 16 bytes. Both stay in GPU memory from frame to frame
module Instance;

// The bits of a primitive's flags: it casts the sun's shadows, it moved this step, its transform mirrors it, it moved lately and is
// kept out of the kept shadow map
public static const uint InstanceCastsShadows = 1;
public static const uint InstanceMoved = 2;
public static const uint InstanceMirrored = 4;
public static const uint InstanceMovingLately = 8;

// One placed mesh
public struct FPrimitive
{
    // Mesh to world space as three rows of a 3x4 matrix; the last column is its place relative to the world's origin
    public float4 Rows[3];

    // The sphere around it in the world, relative to the world's origin: center and radius
    public float4 Sphere;

    // Multiplies its materials' base color
    public float3 Tint;

    // Multiplies the light its materials give off
    public float EmissiveScale;

    // The number its caller gave it, which lasts from frame to frame
    public uint Id;

    // InstanceCastsShadows, InstanceMoved, InstanceMirrored and InstanceMovingLately
    public uint Flags;

    // Which cell of its materials' numbered images it shows
    public uint Cell;

    // The frame it was last sent to the GPU in
    public uint UploadFrame;
};

// One run of a placed mesh's triangles
public struct FSection
{
    // Its primitive; all bits set where the section is free
    public uint Primitive;

    // Its batch: the draw it is in
    public uint Batch;

    // Its material's slot in the material buffer
    public uint Material;

    // Its level of detail in the low 8 bits, how many levels its mesh has in the next 8
    public uint Lod;
};

// The section record of a free section
public static const uint FreeSection = 0xFFFFFFFFu;

// Point of the mesh placed in the world relative to Eye: the eye is taken from the place before the
// turned and scaled point is added, so precision stays near the eye far from the world's origin
public float3 PlacePoint(FPrimitive Primitive, float3 Eye, float3 Point)
{
    const float3 Place = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w) - Eye;
    return Place + PlaceVector(Primitive, Point);
}

// Vector of the mesh turned and scaled into the world
public float3 PlaceVector(FPrimitive Primitive, float3 Vector)
{
    return float3(dot(Primitive.Rows[0].xyz, Vector), dot(Primitive.Rows[1].xyz, Vector), dot(Primitive.Rows[2].xyz, Vector));
}

// The squared length of each of the mesh's axes in the world
public float3 AxisLengths(FPrimitive Primitive)
{
    return Primitive.Rows[0].xyz * Primitive.Rows[0].xyz + Primitive.Rows[1].xyz * Primitive.Rows[1].xyz + Primitive.Rows[2].xyz * Primitive.Rows[2].xyz;
}

// Point moved by the matrix given by its columns
public float4 Transform(float4 Columns[4], float4 Point)
{
    return Columns[0] * Point.x + Columns[1] * Point.y + Columns[2] * Point.z + Columns[3] * Point.w;
}
