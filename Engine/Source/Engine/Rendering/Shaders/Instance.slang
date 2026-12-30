// Placed meshes as the scene shaders read them: primitives, sections, materials and draws
module Instance;

// The bits of a primitive's flags
public static const uint InstanceCastsShadows = 1;
public static const uint InstanceMoved = 2;
public static const uint InstanceMirrored = 4;
public static const uint InstanceMovesOnGpu = 8;
public static const uint InstanceKeepsRoundEdges = 16;

// From this bit on, 8 bits long: the number of its detail rules
public static const uint InstanceRulesShift = 8;

// One placed mesh
public struct FPrimitive
{
    // Mesh to world space as three rows of a 3x4 matrix
    public float4 Rows[3];

    // The sphere around it in the world, relative to the world's origin: center and radius
    public float4 Sphere;

    // Multiplies its materials' base color
    public float3 Tint;

    // Multiplies the light its materials give off
    public float EmissiveScale;

    // The number its caller gave it, which lasts from frame to frame
    public uint Id;

    // The Instance flag bits, such as InstanceCastsShadows and InstanceMoved, the number of its detail rules, and in the high 16
    // bits one more than the number of the way that the wind moves it; 0 when none of it sways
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

    // Where the bits start that say which of its clusters the camera saw, in words of 32
    public uint SeenClusters;
};

// One cluster of a mesh: up to 128 triangles side by side
public struct FCluster
{
    // The sphere around it, in the mesh's own space
    public float3 Center;
    public float Radius;

    // The direction its triangles face, and the sine of how far they turn from it; 1 when every way
    public float3 ConeAxis;
    public float ConeCutoff;

    // Its indices in its mesh page
    public uint FirstIndex;
    public uint IndexCount;

    // Among its section's groups: the finer one it is a simpler copy of, and the one it is in that simpler
    // clusters can take the place of; NoGroup without one
    public uint Group;
    public uint Parent;
};

// Clusters side by side that simpler ones take the place of, all at once
public struct FClusterGroup
{
    // The sphere whose distance decides for all of them, in the mesh's own space
    public float3 Center;
    public float Radius;

    // How far their simpler copy strays from the full mesh, in centimeters
    public float Error;

    // How often the triangles of their simpler copy were made simpler, and from bit 8 on, how many of the clusters before the
    // first of them a view shows at most
    public uint LevelAndShown;

    // The first of them among their section's clusters, and the most error of this group and all after it
    public uint FirstCluster;
    public float LaterError;
};

// Up to BlockSize clusters of one section side by side, skipped by one test when none of them can show
public struct FClusterBlock
{
    // The sphere around its clusters, in the mesh's own space
    public float3 Center;
    public float Radius;

    // The sphere whose distance decides for the levels of its clusters
    public float3 DetailCenter;
    public float DetailRadius;

    // The most error of what is simpler than its clusters, and the least of the clusters themselves
    public float MostError;
    public float LeastError;
    public uint2 Unused;
};

// How many clusters each block has, but the last of a section
public static const uint BlockSize = 64;

// The group of a cluster of the full mesh, and the group that takes the place of the simplest ones
public static const uint NoGroup = 0xFFFFFFFFu;

// The bits of a batch's cluster flags: its clusters may be left out when they face away from the
// camera, and when they face away from the sun
public static const uint ClusterConeCamera = 1;
public static const uint ClusterConeShadow = 2;

// The bit of a batch whose clusters follow a pose: only the sphere around the whole placed mesh holds for them
public static const uint ClusterPosed = 4;

// The same: it casts no shadow, as light passes through its material
public static const uint ClusterNoShadow = 8;

// One draw of a scene: a run of one mesh's triangles, with every section that shows it
public struct FBatchDraw
{
    // The lowest corner of the box around the mesh's part, in the mesh's own space
    public float3 Corner;

    // Its draw, counted within a view
    public uint Draw;

    // Its triangles' clusters, how many, and what may be left out of them, as ClusterCone bits
    public FCluster* Clusters;
    public uint ClusterCount;
    public uint ClusterFlags;

    // The most of them that one view can show: the finest ones
    public uint MostShown;

    // The groups and the blocks of its clusters, and how many groups
    public uint GroupCount;
    public FClusterGroup* Groups;
    public FClusterBlock* Blocks;

    // The sphere around the spheres of all its groups, in the mesh's own space
    public float3 DetailCenter;
    public float DetailRadius;

    // The error that every view allows it, in the mesh's own centimeters: a mesh in a pose may have no corners for less
    public float LeastError;
    uint Unused;
};

// The section record of a free section
public static const uint FreeSection = 0xFFFFFFFFu;

// A mesh point placed in the world relative to Eye
public float3 PlacePoint(FPrimitive Primitive, float3 Eye, float3 Point)
{
    const float3 Place = float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w) - Eye;
    if ((Primitive.Flags & InstanceKeepsRoundEdges) != 0)
    {
        Point = KeepRoundEdges(Primitive, Point);
    }
    return Place + PlaceVector(Primitive, Point);
}

// Where the point Place of Primitive was when Primitive was as Last says; both relative to Eye
public float3 MovePoint(FPrimitive Primitive, FPrimitive Last, float3 Eye, float3 Place)
{
    const float3 First = Primitive.Rows[0].xyz;
    const float3 Second = Primitive.Rows[1].xyz;
    const float3 Third = Primitive.Rows[2].xyz;
    const float3 Away = Place - (float3(Primitive.Rows[0].w, Primitive.Rows[1].w, Primitive.Rows[2].w) - Eye);

    // Back into the mesh's own space by the inverse of its turn and scale
    const float3 Across = cross(Second, Third);
    const float Volume = dot(First, Across);
    if (Volume == 0.0)
    {
        return Place;
    }
    const float3 Point = (Across * Away.x + cross(Third, First) * Away.y + cross(First, Second) * Away.z) / Volume;
    return float3(Last.Rows[0].w, Last.Rows[1].w, Last.Rows[2].w) - Eye + PlaceVector(Last, Point);
}

// Moves a round-edge cube's point so scaling stretches its middle, not its edges
float3 KeepRoundEdges(FPrimitive Primitive, float3 Point)
{
    // The sphere goes through the corners of the cube, at the largest scale
    const float3 Scale = sqrt(max(AxisLengths(Primitive), 1e-8));
    const float Half = Primitive.Sphere.w / (sqrt(3.0) * max(Scale.x, max(Scale.y, Scale.z)));
    const float Width = min(1.0, 4.0 * min(Scale.x, min(Scale.y, Scale.z)));
    return sign(Point) * (Half - (Half - abs(Point)) * Width / Scale);
}

// The mesh normal turned into the world, of any length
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

// True when the material of some of Primitive lets the wind move it
public bool MaySway(FPrimitive Primitive)
{
    return (Primitive.Flags >> 16) != 0;
}

// What moves a placed mesh in this frame, found once where it stands
public struct FSwayForce
{
    // The air that the sources of the wind move there, and how strong the gust is, as times the usual wind
    public float3 Air;
    public float Gust;

    // The most that something pushes a part of it aside, from 0 to 1
    public float Push;
};

// How the GPU moves a placed mesh in this frame. Whatever moves it writes this, such as the wind, and culling and shadows read it
// without knowing who that was
public struct FMovement
{
    // How far any part of it is from where it rests, and how far it went since the frame before; both at the most, in centimeters
    public float Reach;
    public float Moved;
};

// True when something moves Primitive on the GPU, so it has an FMovement while Movements is not null
public bool MovesOnGpu(FPrimitive Primitive)
{
    return (Primitive.Flags & InstanceMovesOnGpu) != 0;
}

// How far any part of Primitive, which is Index, is from where it rests at the most. Movements is null when nothing moves
public float GetReach(FPrimitive Primitive, FMovement* Movements, uint Index)
{
    return Movements != nullptr && MovesOnGpu(Primitive) ? Movements[Index].Reach : 0.0;
}

// How the wind moves a part of a mesh
public struct FSway
{
    // How far each centimeter of it bends in a wind of the usual speed, in radians; 0 to stand still
    public float Bend;

    // How often it swings back and forth in a second
    public float Swings;

    // How far its parts shake in a wind of the usual speed, in centimeters
    public float Flutter;

    // 0 when it stands on its origin, 1 when it hangs or sticks out from it
    public uint HeldAt;
};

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

    // How many times the images repeat across the texture coordinates; 1 for a material with layers
    public float Tiling;

    // How many layers follow in the next slots; 0 for a plain material
    public uint LayerCount;

    // The image whose channels weigh the first four layers, or, in every fourth layer, it and the next three; 0 for none
    public uint LayerWeightsTexture;

    // The color of the grid's lines, packed, as display values
    public uint LineColor;

    // How wide a square of the grid is, in centimeters; 0 for no grid
    public float Square;

    // In every fourth layer, the image over the weights of it and the next three; 0 for none
    public uint PaintTexture;

    // The columns and rows of the layers' paint images whose outer pixels lie on the edges; 1 for plain images
    public uint PaintColumns;
    public uint PaintRows;

    // How much the height in the layers' alpha sharpens the seams between them
    public float HeightBlend;

    // How many times a layer repeats for each centimeter along X and Y on steep ground; 0 stretches it from above
    public float SideRepeatX;
    public float SideRepeatY;

    // For water: how deep one sees into it, its largest waves, how fast it flows, and how deep foam reaches, in centimeters
    public float Clearness;
    public float WaveHeight;
    public float WaveLength;
    public float Flow;
    public float Foam;

    // 1 when its back is lit like its front
    public uint BackAlike;

    // The shader of the graph that it is made of, whose numbers follow in the next slots; 0 for none
    public uint Graph;
    uint Unused[3];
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

// The texture coordinate moved onto the instance's cell and repeated
public float2 CellCoordinate(float2 Coordinate, FMaterial Material, uint Cell)
{
    const uint Column = Cell % Material.CellColumns;
    const uint Row = (Cell / Material.CellColumns) % Material.CellRows;
    return (Coordinate + float2(Column, Row) / float2(Material.CellColumns, Material.CellRows)) * Material.Tiling;
}

// Whether a cut-out material drops a point whose sampled base color alpha is Alpha
public bool IsCutOut(FMaterial Material, float Alpha)
{
    return Alpha * Material.BaseColor.a < Material.AlphaCutoff;
}
