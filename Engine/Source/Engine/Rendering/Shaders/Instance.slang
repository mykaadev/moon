// Placed meshes as the scene's shaders read them: a primitive per placed mesh, 96 bytes, a section
// per run of its triangles, 16 bytes, and a material per section, 96 bytes. All stay in GPU memory
// from frame to frame. A draw per run, 32 bytes, is written each frame
module Instance;

// The bits of a primitive's flags: it casts the sun's shadows, it moved this step, its transform
// mirrors it, it moved lately and is kept out of the kept shadow map, it is a cube whose round edges
// keep their width under any scale
public static const uint InstanceCastsShadows = 1;
public static const uint InstanceMoved = 2;
public static const uint InstanceMirrored = 4;
public static const uint InstanceMovingLately = 8;
public static const uint InstanceKeepsRoundEdges = 16;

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

    // InstanceCastsShadows, InstanceMoved, InstanceMirrored, InstanceMovingLately and InstanceKeepsRoundEdges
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

// One draw of a scene: a run of one mesh's triangles, with every section that shows it
public struct FBatchDraw
{
    // The lowest corner of the box around the mesh's part, in the mesh's own space: where a material's grid starts
    public float3 Corner;

    // Its draw, counted within a view
    public uint Draw;

    // How far its level strays from the full mesh at most, and how far the next simpler level does,
    // in centimeters of the mesh's own space: a view picks it when the error it allows is at least
    // the first and below the second
    public float LodError;
    public float NextLodError;
    public uint2 Unused;
};

// The section record of a free section
public static const uint FreeSection = 0xFFFFFFFFu;

// Point of the mesh placed in the world relative to Eye: the eye is taken from the place before the
// turned and scaled point is added, so precision stays near the eye far from the world's origin
public float3 PlacePoint(FPrimitive Primitive, float3 Eye, float3 Point)
{
    const float3 Place = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w) - Eye;
    if ((Primitive.Flags & InstanceKeepsRoundEdges) != 0)
    {
        Point = KeepRoundEdges(Primitive, Point);
    }
    return Place + PlaceVector(Primitive, Point);
}

// Point of a cube with round edges, moved so that the scale of Primitive stretches the middle of the
// cube and not its edges. A cube thinner than a quarter gets narrower edges, so both sides stay apart
float3 KeepRoundEdges(FPrimitive Primitive, float3 Point)
{
    // The sphere goes through the corners of the cube, at the largest scale
    const float3 Scale = sqrt(max(AxisLengths(Primitive), 1e-8));
    const float Half = Primitive.Sphere.w / (sqrt(3.0) * max(Scale.x, max(Scale.y, Scale.z)));
    const float Width = min(1.0, 4.0 * min(Scale.x, min(Scale.y, Scale.z)));
    return sign(Point) * (Half - (Half - abs(Point)) * Width / Scale);
}

// Normal of the mesh turned into the world, of any length. Under an uneven scale a normal shrinks along the
// axes the mesh grows along: dividing it by each axis's squared length before the transform does that,
// guarded for a flattened axis. Round edges that keep their width are only turned
public float3 PlaceNormal(FPrimitive Primitive, float3 Normal)
{
    const float3 Squared = max(AxisLengths(Primitive), 1e-8);
    const bool bKeeps = (Primitive.Flags & InstanceKeepsRoundEdges) != 0;
    return PlaceVector(Primitive, Normal / (bKeeps ? sqrt(Squared) : Squared));
}

// Vector of the mesh turned and scaled into the world
public float3 PlaceVector(FPrimitive Primitive, float3 Vector)
{
    return float3(dot(Primitive.Rows[0].xyz, Vector),
                  dot(Primitive.Rows[1].xyz, Vector),
                  dot(Primitive.Rows[2].xyz, Vector));
}

// The squared length of each of the mesh's axes in the world
public float3 AxisLengths(FPrimitive Primitive)
{
    const float3 First = Primitive.Rows[0].xyz;
    const float3 Second = Primitive.Rows[1].xyz;
    const float3 Third = Primitive.Rows[2].xyz;
    return First * First + Second * Second + Third * Third;
}

// How one run of a mesh's triangles looks
public struct FMaterial
{
    // Linear base color and opacity
    public float4 BaseColor;

    // Light the surface gives off itself, in nits
    public float3 Emissive;

    // Points whose coverage is below this are cut out; 0 for a surface drawn whole
    public float AlphaCutoff;

    // 0 for non-metals, 1 for metals
    public float Metallic;

    // 0 for a mirror, 1 for chalk
    public float Roughness;

    // How strongly the normal image tilts the surface
    public float NormalScale;

    // How much of the occlusion image applies
    public float OcclusionStrength;

    // The base color image's index among all textures; 0 for none
    public uint BaseColorTexture;

    // The normal image's index among all textures; 0 for none
    public uint NormalTexture;

    // The metal (blue) and roughness (green) image's index among all textures; 0 for none
    public uint MetalRoughTexture;

    // The occlusion image's index among all textures; 0 for none
    public uint OcclusionTexture;

    // The emissive image's index among all textures; 0 for none
    public uint EmissiveTexture;

    // How many cells across the images are split into
    public uint CellColumns;

    // How many cells down the images are split into
    public uint CellRows;

    // For a layer, how many times its images repeat across the texture coordinates
    public float Tiling;

    // How many layers follow in the next slots, each a material of its own whose images blend in;
    // 0 for a plain material
    public uint LayerCount;

    // The image whose red, green, blue and alpha weigh the layers in order; 0 for none, which weighs them equally
    public uint LayerWeightsTexture;

    // The color of the grid's lines, packed, as display values; its opacity is how much they cover the base color
    public uint LineColor;

    // How wide a square of the grid is, in centimeters; 0 for no grid
    public float Square;
};

// One vertex of a mesh as the pages store it: the position in one stream, the rest in a second
public struct FVertexInput
{
    public float3 Position : POSITION;
    public float3 Normal : NORMAL;
    public float2 TextureCoordinate : TEXCOORD0;

    // The direction the texture's U grows along, and which way V runs; zero without tangents
    public float4 Tangent : TANGENT;
};

// The texture coordinate moved onto the instance's cell: the model's coordinates cover the first
// cell, at the image's top left, and cells count across, then down
public float2 CellCoordinate(float2 Coordinate, FMaterial Material, uint Cell)
{
    const uint Column = Cell % Material.CellColumns;
    const uint Row = (Cell / Material.CellColumns) % Material.CellRows;
    return Coordinate + float2(Column, Row) / float2(Material.CellColumns, Material.CellRows);
}

// Whether a cut-out material drops a point whose sampled base color alpha is Alpha
public bool IsCutOut(FMaterial Material, float Alpha)
{
    return Alpha * Material.BaseColor.a < Material.AlphaCutoff;
}
