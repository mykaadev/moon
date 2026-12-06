#include "Meshes/Library/FGltfFile.h"

#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImageFile.h"
#include "Images/Library/FImages.h"
#include "Meshes/Library/FMeshes.h"
#include "Profiling/MTraceScope.h"

#include <cgltf.h>
#include <mikktspace.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

// Centimeters in one of glTF's meters
static constexpr float CentimetersPerMeter = 100.0f;

// glTF gives emission in watts per square meter per steradian; lumens per watt at the eye's peak
static constexpr float LumensPerWatt = 683.0f;

// The most levels of detail a model may have beside the full mesh

// The start of the name of a node that moves on its own
static constexpr FStringView PartPrefix = "PART_";

// A model being read: the file, the mesh it becomes, and what is gathered on the way
struct FGltfImport final
{
    // The triangles of one primitive, before they are put in order
    struct FRun final
    {
        /** Its level of detail */
        int32 Lod = 0;

        /** Its material among the mesh's */
        int32 Material = 0;

        /** Its part among the mesh's, or -1 for the body */
        int32 Part = -1;

        /** Its first corner among the mesh's */
        int32 FirstVertex = 0;

        /** How many corners it adds, in a row from FirstVertex */
        int32 VertexCount = 0;

        /** Three per triangle, each naming a corner among the mesh's */
        TArray<uint32> Indices{};
    };

    /** The parsed file, until it is freed */
    const cgltf_data* Data = nullptr;

    /** The mesh it becomes */
    FMeshData Mesh{};

    /** The triangles of each primitive, in the order of the nodes */
    TArray<FRun> Runs{};

    // Where a part's node is in the file, which its corners are moved back by
    struct FPartSpace final
    {
        /** The node's world matrix inverted, in the file's axes and meters, by columns */
        float Inverse[16] = {};
    };

    /** One per part, in the order of the mesh's parts */
    TArray<FPartSpace> PartSpaces{};

    /** For each corner, 1 when the file gives its tangent */
    TArray<uint8> FileTangents{};

    /** True when a material has a normal map, so every corner needs a tangent */
    bool bTangents = false;

    /** The levels of detail beside the full mesh that nodes hold, one bit for each: bit 1 for _LOD1 up to bit 7 */
    uint8 LodMask = 0;
};

TResult<FMeshData> FGltfFile::Load(FStringView FilePath)
{
    ENGINE_TRACE_SCOPE("Gltf.Load");
    TResult<cgltf_data*> Opened = Open(FilePath);
    if (Opened.IsError())
    {
        return Opened.GetError();
    }
    cgltf_data* const Data = Opened.GetValue();
    FGltfImport Import{.Data = Data};
    AddMaterials(Import);
    const cgltf_scene* const Scene = Data->scene != nullptr ? Data->scene : (Data->scenes_count > 0 ? &Data->scenes[0] : nullptr);
    TResult<void> Result;
    if (Scene != nullptr)
    {
        for (cgltf_size Index = 0; Index < Scene->nodes_count && Result.IsOk(); ++Index)
        {
            Result = AddNode(Import, *Scene->nodes[Index], -1, 0, -1, {});
        }
    }
    cgltf_free(Data);
    Import.Data = nullptr;
    if (Result.IsError())
    {
        return MakeError("The glTF model '{}': {}", FilePath, Result.GetError().Message);
    }

    // Levels of detail count up from 1 without a gap; with one missing, the levels above it move down to close it
    for (int32 Lod = 1; (Import.LodMask >> Lod) != 0; ++Lod)
    {
        if ((Import.LodMask & (1u << Lod)) == 0)
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("No node holds the level of detail _LOD{}, though higher ones exist.", Lod));
        }
    }
    for (FGltfImport::FRun& Run : Import.Runs)
    {
        int32 Present = 0;
        for (int32 Below = 0; Below < Run.Lod; ++Below)
        {
            Present += static_cast<int32>((Import.LodMask >> Below) & 1u);
        }
        Run.Lod = Present;
    }

    AddSections(Import);
    if (Import.bTangents)
    {
        MakeTangents(Import);
    }
    FMeshes::Finish(Import.Mesh);
    if (FMeshes::GetFullTriangles(Import.Mesh).IsEmpty() && Import.Mesh.Parts.IsEmpty())
    {
        return MakeError("The glTF model '{}' has no triangles.", FilePath);
    }
    return MoveTemp(Import.Mesh);
}

TResult<TArray<FImage>> FGltfFile::LoadImages(FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings)
{
    ENGINE_TRACE_SCOPE("Gltf.LoadImages");
    TResult<cgltf_data*> Opened = Open(FilePath);
    if (Opened.IsError())
    {
        return Opened.GetError();
    }
    const cgltf_data& Data = *Opened.GetValue();
    const FString Directory = FPath::GetDirectory(FilePath);
    TArray<FImage> Images;
    Images.SetNum(MeshImages.Num());
    for (int32 Index = 0; Index < Images.Num(); ++Index)
    {
        const int32 FileImage = MeshImages[Index].FileImage;
        if (FileImage < 0 || static_cast<cgltf_size>(FileImage) >= Data.images_count)
        {
            OutWarnings.AddUnique(FString::Format("The image {} is not in the file, so it is left out.", FileImage));
            continue;
        }
        TResult<FImage> Decoded = ReadImage(Data.images[FileImage], Directory);
        if (Decoded.IsError())
        {
            const FString Name = Data.images[FileImage].name != nullptr ? FString(Data.images[FileImage].name) : FString::Format("image {}", FileImage);
            OutWarnings.AddUnique(FString::Format("The {} cannot be read, so it is left out: {}", Name, Decoded.GetError().Message));
            continue;
        }
        Images[Index] = Decoded.StealValue();
        Images[Index].bSrgb = MeshImages[Index].bSrgb;
        if (const TResult<void> Made = FImages::MakeMips(Images[Index], MeshImages[Index].Cutoff); Made.IsError())
        {
            OutWarnings.Add(FString::Format("The smaller sizes of image {} cannot be made: {}", Index, Made.GetError().Message));
        }
    }
    cgltf_free(Opened.GetValue());
    return Images;
}

TResult<cgltf_data*> FGltfFile::Open(FStringView FilePath)
{
    const FString Path(FilePath);
    cgltf_options Options{};
    cgltf_data* Data = nullptr;
    if (cgltf_parse_file(&Options, Path.GetCStr(), &Data) != cgltf_result_success)
    {
        return MakeError("Cannot read the glTF model '{}'.", FilePath);
    }
    if (cgltf_load_buffers(&Options, Data, Path.GetCStr()) != cgltf_result_success)
    {
        cgltf_free(Data);
        return MakeError("Cannot read the data files of the glTF model '{}'.", FilePath);
    }
    return Data;
}

void FGltfFile::AddMaterials(FGltfImport& Import)
{
    const cgltf_data& Data = *Import.Data;
    for (cgltf_size Index = 0; Index < Data.materials_count; ++Index)
    {
        const cgltf_material& Source = Data.materials[Index];
        const FString Name = Source.name != nullptr ? FString(Source.name) : FString::Format("{}", Index);
        FMeshMaterial Material;
        if (Source.alpha_mode == cgltf_alpha_mode_mask)
        {
            Material.AlphaCutoff = Source.alpha_cutoff;
        }
        else if (Source.alpha_mode == cgltf_alpha_mode_blend)
        {
            // See-through surfaces are not drawn yet; cutting out at half coverage keeps their shape
            Material.AlphaCutoff = 0.5f;
            Import.Mesh.Warnings.AddUnique(FString::Format("The material '{}' is see-through, which draws as cut out where its coverage is below half.", Name));
        }
        if (Source.has_pbr_metallic_roughness)
        {
            // A cut-out's base color image keeps its coverage at every size: its alpha is cut where, times the color's own alpha, it falls below the cutoff
            const cgltf_pbr_metallic_roughness& Pbr = Source.pbr_metallic_roughness;
            Material.BaseColor = {Pbr.base_color_factor[0], Pbr.base_color_factor[1], Pbr.base_color_factor[2], Pbr.base_color_factor[3]};
            Material.Metallic = Pbr.metallic_factor;
            Material.Roughness = Pbr.roughness_factor;
            const float ImageCutoff = Material.AlphaCutoff > 0.0f && Material.BaseColor.A > 0.0f ? FMath::Min(Material.AlphaCutoff / Material.BaseColor.A, 1.0f) : 0.0f;
            Material.BaseColorImage = AddImage(Import, Pbr.base_color_texture, true, ImageCutoff, Name);
            Material.MetalRoughImage = AddImage(Import, Pbr.metallic_roughness_texture, false, 0.0f, Name);
        }
        Material.NormalImage = AddImage(Import, Source.normal_texture, false, 0.0f, Name);
        Material.NormalScale = Source.normal_texture.scale;
        Material.OcclusionImage = AddImage(Import, Source.occlusion_texture, false, 0.0f, Name);
        Material.OcclusionStrength = Source.occlusion_texture.scale;
        Material.EmissiveImage = AddImage(Import, Source.emissive_texture, true, 0.0f, Name);
        Import.bTangents = Import.bTangents || Material.NormalImage >= 0;
        const float Strength = (Source.has_emissive_strength ? Source.emissive_strength.emissive_strength : 1.0f) * LumensPerWatt;
        Material.Emissive = {Source.emissive_factor[0] * Strength, Source.emissive_factor[1] * Strength, Source.emissive_factor[2] * Strength, 0.0f};
        Material.bDoubleSided = Source.double_sided != 0;
        if (Source.extras.data != nullptr && !ReadCells(Source.extras.data, Material))
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("The material '{}' has Cells that are not two whole numbers from 1 to 256, so they are ignored.", Name));
        }

        // Features the engine does not draw, each named once
        struct FFeature final
        {
            /** True when the material uses it */
            bool bUsed = false;

            /** Its name in warnings */
            const char* Name = nullptr;
        };
        const FFeature Ignored[] = {
            {Source.has_pbr_specular_glossiness != 0, "specular-glossiness"},
            {Source.has_clearcoat != 0, "clearcoat"},
            {Source.has_transmission != 0, "transmission"},
            {Source.has_volume != 0, "volume"},
            {Source.has_specular != 0, "specular"},
            {Source.has_sheen != 0, "sheen"},
            {Source.has_iridescence != 0, "iridescence"},
            {Source.has_diffuse_transmission != 0, "diffuse transmission"},
            {Source.has_anisotropy != 0, "anisotropy"},
            {Source.has_dispersion != 0, "dispersion"},
            {Source.unlit != 0, "unlit"},
        };
        for (const FFeature& Feature : Ignored)
        {
            if (Feature.bUsed)
            {
                Import.Mesh.Warnings.AddUnique(FString::Format("Material feature ignored: {}.", Feature.Name));
            }
        }
        Import.Mesh.Materials.Add(Material);
    }

    // The material of primitives that name none
    Import.Mesh.Materials.Add(FMeshMaterial());
}

TResult<void> FGltfFile::AddNode(FGltfImport& Import, const cgltf_node& Node, int32 Parent, int32 ParentLod, int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision)
{
    const int32 Index = Import.Mesh.Nodes.Num();
    const FString Name = Node.name != nullptr ? FString(Node.name) : FString::Format("Node {}", cgltf_node_index(Import.Data, &Node));

    // A node's own name gives its role; without one it keeps the role of the node above it
    const TOptional<EMeshCollisionShape> OwnCollision = GetCollisionShape(Name);
    const TOptional<EMeshCollisionShape> Collision = OwnCollision.IsSet() ? OwnCollision : ParentCollision;
    const int32 OwnLod = FMeshes::GetLod(Name);
    const int32 Lod = OwnLod > 0 ? OwnLod : ParentLod;
    float Local[16];
    cgltf_node_transform_local(&Node, Local);
    Import.Mesh.Nodes.Add({.Name = Name, .Parent = Parent, .Transform = ToEngineTransform(Local), .bSocket = Node.mesh == nullptr && Node.children_count == 0 && !Collision.IsSet()});

    // A part is known by its name without the level of detail, so its simpler levels join it
    float World[16];
    cgltf_node_transform_world(&Node, World);
    int32 Part = ParentPart;
    if (!Collision.IsSet() && Name.StartsWith(PartPrefix, ECaseSensitivity::Insensitive))
    {
        Part = FMeshes::FindPart(Import.Mesh, Name);
        if (Part < 0)
        {
            Part = Import.Mesh.Parts.Num();
            Import.Mesh.Parts.Add({.Node = Index, .Parent = ParentPart});
            InvertAffine(World, Import.PartSpaces.Emplace().Inverse);
        }
    }

    // A part's corners lie in its own space, so an entity that draws it places it
    float Placed[16];
    if (Part >= 0)
    {
        Multiply(Import.PartSpaces[Part].Inverse, World, Placed);
    }
    else
    {
        std::memcpy(Placed, World, sizeof(Placed));
    }

    // A node turned under an uneven scale is sheared, which a place, a rotation and a scale cannot hold
    const FVector Columns[3] = {{World[0], World[1], World[2]}, {World[4], World[5], World[6]}, {World[8], World[9], World[10]}};
    for (int32 First = 0; First < 3; ++First)
    {
        const FVector& A = Columns[First];
        const FVector& B = Columns[(First + 1) % 3];
        if (FMath::Abs(FVector::DotProduct(A, B)) > 1.0e-3f * A.Length() * B.Length())
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' is turned under a node with uneven scale, so its place as a node is only close.", Name));
            break;
        }
    }

    if (Node.light != nullptr && !Collision.IsSet())
    {
        AddLight(Import, *Node.light, World, Lod, Name);
    }
    if (Collision.IsSet())
    {
        // An empty node that only groups others gives no shape of its own; a shape under a part moves with it
        if (Node.mesh != nullptr || Node.children_count == 0)
        {
            AddCollision(Import, Node, Collision.GetValue(), Index, Part, Name);
        }
    }
    else if (Node.mesh != nullptr)
    {
        Import.LodMask |= static_cast<uint8>(1u << Lod);
        if (FVector::DotProduct(Columns[0], FVector::CrossProduct(Columns[1], Columns[2])) < 0.0f)
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' is mirrored; its triangles are turned around so they face the way their normals do.", Name));
        }
        for (cgltf_size Primitive = 0; Primitive < Node.mesh->primitives_count; ++Primitive)
        {
            if (const TResult<void> Added = AddPrimitive(Import, Node.mesh->primitives[Primitive], Placed, Lod, Part, Name); Added.IsError())
            {
                return Added;
            }
        }
    }
    for (cgltf_size Child = 0; Child < Node.children_count; ++Child)
    {
        if (const TResult<void> Added = AddNode(Import, *Node.children[Child], Index, Lod, Part, Collision); Added.IsError())
        {
            return Added;
        }
    }
    return {};
}

void FGltfFile::AddLight(FGltfImport& Import, const cgltf_light& Light, const float (&World)[16], int32 Lod, FStringView Name)
{
    if (Light.type != cgltf_light_type_point && Light.type != cgltf_light_type_spot)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' holds a directional light, which is left out; a scene's sun is a directional light component.", Name));
        return;
    }
    if (Lod > 0)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' holds a light under a level of detail, which is left out; the full mesh's lights shine at every distance.", Name));
        return;
    }

    // A light shines along its node's -Z; a range of 0 means none was given
    const FVector Axis = ToEngine(-World[8], -World[9], -World[10], 1.0f);
    const float Length = Axis.Length();
    const bool bSpot = Light.type == cgltf_light_type_spot;
    const float Outer = bSpot ? FMath::RadiansToDegrees(Light.spot_outer_cone_angle) : 180.0f;
    Import.Mesh.Lights.Add({.Position = ToEngine(World[12], World[13], World[14], CentimetersPerMeter),
        .Direction = Length > 1.0e-12f ? Axis / Length : FVector::Forward(),
        .Color = {Light.color[0], Light.color[1], Light.color[2], 1.0f},
        .Intensity = FMath::Max(Light.intensity, 0.0f),
        .Range = FMath::Max(Light.range, 0.0f) * CentimetersPerMeter,
        .InnerConeAngle = bSpot ? FMath::Min(FMath::RadiansToDegrees(Light.spot_inner_cone_angle), Outer) : 0.0f,
        .OuterConeAngle = Outer});
}

TResult<void> FGltfFile::AddPrimitive(FGltfImport& Import, const cgltf_primitive& Primitive, const float (&World)[16], int32 Lod, int32 Part, FStringView Name)
{
    FMeshData& Mesh = Import.Mesh;
    if (Primitive.type != cgltf_primitive_type_triangles)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' has points or lines, which are left out.", Name));
        return {};
    }
    const cgltf_accessor* Positions = nullptr;
    const cgltf_accessor* Normals = nullptr;
    const cgltf_accessor* Coordinates = nullptr;
    const cgltf_accessor* Tangents = nullptr;
    for (cgltf_size Index = 0; Index < Primitive.attributes_count; ++Index)
    {
        const cgltf_attribute& Attribute = Primitive.attributes[Index];
        if (Attribute.type == cgltf_attribute_type_position)
        {
            Positions = Attribute.data;
        }
        else if (Attribute.type == cgltf_attribute_type_normal)
        {
            Normals = Attribute.data;
        }
        else if (Attribute.type == cgltf_attribute_type_texcoord && Attribute.index == 0)
        {
            Coordinates = Attribute.data;
        }
        else if (Attribute.type == cgltf_attribute_type_tangent)
        {
            Tangents = Attribute.data;
        }
    }
    if (Positions == nullptr)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' has triangles without positions, which are left out.", Name));
        return {};
    }
    const int32 Material = Primitive.material != nullptr ? static_cast<int32>(cgltf_material_index(Import.Data, Primitive.material)) : Mesh.Materials.Num() - 1;
    const FMeshMaterial& Painted = Mesh.Materials[Material];
    const bool bImages = Painted.BaseColorImage >= 0 || Painted.MetalRoughImage >= 0 || Painted.NormalImage >= 0 || Painted.OcclusionImage >= 0 || Painted.EmissiveImage >= 0;
    if (Coordinates == nullptr && bImages)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' has a material with images but no texture coordinates; it draws without them.", Name));
    }

    // Positions and tangents move with the node's matrix; normals with its inverse transpose,
    // whose columns are the cross products of the matrix's columns over its determinant
    const FVector Columns[3] = {{World[0], World[1], World[2]}, {World[4], World[5], World[6]}, {World[8], World[9], World[10]}};
    const FVector Cofactors[3] = {FVector::CrossProduct(Columns[1], Columns[2]), FVector::CrossProduct(Columns[2], Columns[0]), FVector::CrossProduct(Columns[0], Columns[1])};
    const float Determinant = FVector::DotProduct(Columns[0], Cofactors[0]);
    const float Side = Determinant < 0.0f ? -1.0f : 1.0f;
    const int32 FirstVertex = Mesh.Vertices.Num();
    const int32 Count = static_cast<int32>(Positions->count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        float Position[3] = {};
        float Normal[3] = {0.0f, 1.0f, 0.0f};
        float Coordinate[2] = {};
        cgltf_accessor_read_float(Positions, static_cast<cgltf_size>(Index), Position, 3);
        if (Normals != nullptr)
        {
            cgltf_accessor_read_float(Normals, static_cast<cgltf_size>(Index), Normal, 3);
        }
        if (Coordinates != nullptr)
        {
            cgltf_accessor_read_float(Coordinates, static_cast<cgltf_size>(Index), Coordinate, 2);
        }
        const FVector Moved = Columns[0] * Position[0] + Columns[1] * Position[1] + Columns[2] * Position[2] + FVector{World[12], World[13], World[14]};
        const FVector Turned = (Cofactors[0] * Normal[0] + Cofactors[1] * Normal[1] + Cofactors[2] * Normal[2]) * Side;
        Mesh.Vertices.Add({.Position = ToEngine(Moved.X, Moved.Y, Moved.Z, CentimetersPerMeter),
            .Normal = ToEngine(Turned.X, Turned.Y, Turned.Z, 1.0f).GetSafeNormal(),
            .TextureCoordinate = {Coordinate[0], Coordinate[1]}});

        // The engine's axes mirror glTF's, which turns the tangent's sign around, as a mirrored node does
        if (Import.bTangents)
        {
            float Tangent[4] = {1.0f, 0.0f, 0.0f, 1.0f};
            if (Tangents != nullptr)
            {
                cgltf_accessor_read_float(Tangents, static_cast<cgltf_size>(Index), Tangent, 4);
            }
            const FVector Along = Columns[0] * Tangent[0] + Columns[1] * Tangent[1] + Columns[2] * Tangent[2];
            Mesh.Tangents.Add({.Direction = ToEngine(Along.X, Along.Y, Along.Z, 1.0f).GetSafeNormal(), .Sign = Tangent[3] < 0.0f ? Side : -Side});
            Import.FileTangents.Add(Tangents != nullptr ? 1 : 0);
        }
    }

    // A mirrored node turns its triangles around, so their front still faces the way their normals do
    FGltfImport::FRun Run{.Lod = Lod, .Material = Material, .Part = Part, .FirstVertex = FirstVertex, .VertexCount = Count};
    const int32 IndexCount = Primitive.indices != nullptr ? static_cast<int32>(Primitive.indices->count) : Count;
    for (int32 Index = 0; Index + 2 < IndexCount; Index += 3)
    {
        uint32 Triangle[3];
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const cgltf_size Read = Primitive.indices != nullptr ? cgltf_accessor_read_index(Primitive.indices, static_cast<cgltf_size>(Index + Corner)) : static_cast<cgltf_size>(Index + Corner);
            if (Read >= static_cast<cgltf_size>(Count))
            {
                return MakeError("the node '{}' names a corner it does not have.", Name);
            }
            Triangle[Corner] = static_cast<uint32>(FirstVertex) + static_cast<uint32>(Read);
        }
        Run.Indices.Add(Triangle[0]);
        Run.Indices.Add(Determinant < 0.0f ? Triangle[2] : Triangle[1]);
        Run.Indices.Add(Determinant < 0.0f ? Triangle[1] : Triangle[2]);
    }

    // Without normals, each corner takes the average facing of its triangles
    if (Normals == nullptr)
    {
        for (int32 Index = FirstVertex; Index < Mesh.Vertices.Num(); ++Index)
        {
            Mesh.Vertices[Index].Normal = FVector::Zero();
        }
        for (int32 Index = 0; Index + 2 < Run.Indices.Num(); Index += 3)
        {
            FMeshVertex& A = Mesh.Vertices[static_cast<int32>(Run.Indices[Index])];
            FMeshVertex& B = Mesh.Vertices[static_cast<int32>(Run.Indices[Index + 1])];
            FMeshVertex& C = Mesh.Vertices[static_cast<int32>(Run.Indices[Index + 2])];
            const FVector Facing = FVector::CrossProduct(C.Position - A.Position, B.Position - A.Position);
            A.Normal = A.Normal + Facing;
            B.Normal = B.Normal + Facing;
            C.Normal = C.Normal + Facing;
        }
        for (int32 Index = FirstVertex; Index < Mesh.Vertices.Num(); ++Index)
        {
            Mesh.Vertices[Index].Normal = Mesh.Vertices[Index].Normal.GetSafeNormal();
        }
    }
    Import.Runs.Add(MoveTemp(Run));
    return {};
}

void FGltfFile::AddCollision(FGltfImport& Import, const cgltf_node& Node, EMeshCollisionShape Shape, int32 NodeIndex, int32 Part, FStringView Name)
{
    FMeshCollision Collision{.Shape = Shape, .Node = NodeIndex, .Part = Part};
    for (cgltf_size Primitive = 0; Node.mesh != nullptr && Primitive < Node.mesh->primitives_count; ++Primitive)
    {
        for (cgltf_size Attribute = 0; Attribute < Node.mesh->primitives[Primitive].attributes_count; ++Attribute)
        {
            const cgltf_attribute& Read = Node.mesh->primitives[Primitive].attributes[Attribute];
            if (Read.type != cgltf_attribute_type_position)
            {
                continue;
            }
            for (cgltf_size Index = 0; Index < Read.data->count; ++Index)
            {
                float Position[3] = {};
                cgltf_accessor_read_float(Read.data, Index, Position, 3);
                Collision.Points.Add(ToEngine(Position[0], Position[1], Position[2], CentimetersPerMeter));
            }
        }
    }

    // Corners that triangles share appear once: sorted, so that equal corners sit side by side
    Collision.Points.Sort([](const FVector& A, const FVector& B)
    {
        return A.X != B.X ? A.X < B.X : (A.Y != B.Y ? A.Y < B.Y : A.Z < B.Z);
    });
    int32 Kept = 0;
    for (int32 Point = 0; Point < Collision.Points.Num(); ++Point)
    {
        if (Kept == 0 || Collision.Points[Point] != Collision.Points[Kept - 1])
        {
            Collision.Points[Kept++] = Collision.Points[Point];
        }
    }
    Collision.Points.SetNum(Kept);
    if (Collision.Points.IsEmpty())
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The collision node '{}' has no triangles, so it gives no shape.", Name));
        return;
    }
    Import.Mesh.Collision.Add(MoveTemp(Collision));
}

void FGltfFile::AddSections(FGltfImport& Import)
{
    FMeshData& Mesh = Import.Mesh;
    Import.Runs.StableSort([](const FGltfImport::FRun& Left, const FGltfImport::FRun& Right)
    {
        if (Left.Lod != Right.Lod)
        {
            return Left.Lod < Right.Lod;
        }
        return Left.Part != Right.Part ? Left.Part < Right.Part : Left.Material < Right.Material;
    });

    // The corners move into the same order, so the full mesh's corners come first
    TArray<FMeshVertex> Vertices;
    TArray<FMeshTangent> Tangents;
    TArray<uint8> FileTangents;
    Vertices.Reserve(Mesh.Vertices.Num());
    for (const FGltfImport::FRun& Run : Import.Runs)
    {
        if (Run.Indices.IsEmpty())
        {
            continue;
        }
        if (Mesh.Sections.IsEmpty() || Mesh.Sections.Last().Lod != Run.Lod || Mesh.Sections.Last().Part != Run.Part || Mesh.Sections.Last().Material != Run.Material)
        {
            Mesh.Sections.Add({.FirstIndex = static_cast<uint32>(Mesh.Indices.Num()), .Material = Run.Material, .Lod = Run.Lod, .Part = Run.Part});
        }
        const uint32 NewFirst = static_cast<uint32>(Vertices.Num());
        for (int32 Vertex = Run.FirstVertex; Vertex < Run.FirstVertex + Run.VertexCount; ++Vertex)
        {
            Vertices.Add(Mesh.Vertices[Vertex]);
            if (Import.bTangents)
            {
                Tangents.Add(Mesh.Tangents[Vertex]);
                FileTangents.Add(Import.FileTangents[Vertex]);
            }
        }
        for (const uint32 Index : Run.Indices)
        {
            Mesh.Indices.Add(Index - static_cast<uint32>(Run.FirstVertex) + NewFirst);
        }
        Mesh.Sections.Last().IndexCount = static_cast<uint32>(Mesh.Indices.Num()) - Mesh.Sections.Last().FirstIndex;
    }
    Mesh.Vertices = MoveTemp(Vertices);
    Mesh.Tangents = MoveTemp(Tangents);
    Import.FileTangents = MoveTemp(FileTangents);
}

void FGltfFile::MakeTangents(FGltfImport& Import)
{
    // The triangles that have a corner without a tangent from the file. MikkTSpace takes a front
    // face as counterclockwise in a right-handed space; the engine's axes are left-handed, so
    // each triangle's last two corners swap places
    TArray<uint32> Faces;
    for (int32 Index = 0; Index + 2 < Import.Mesh.Indices.Num(); Index += 3)
    {
        const uint32 A = Import.Mesh.Indices[Index];
        const uint32 B = Import.Mesh.Indices[Index + 1];
        const uint32 C = Import.Mesh.Indices[Index + 2];
        if (Import.FileTangents[static_cast<int32>(A)] == 0 || Import.FileTangents[static_cast<int32>(B)] == 0 || Import.FileTangents[static_cast<int32>(C)] == 0)
        {
            Faces.Add(A);
            Faces.Add(C);
            Faces.Add(B);
        }
    }
    if (Faces.IsEmpty())
    {
        return;
    }

    // What MikkTSpace reads and writes
    struct FTangentContext final
    {
        /** The mesh, which takes the tangents */
        FMeshData& Mesh;

        /** For each corner, 1 when the file gives its tangent, which stays */
        const TArray<uint8>& FileTangents;

        /** Three corners per triangle */
        const TArray<uint32>& Faces;

        /** The corner Vertex of the triangle Face */
        [[nodiscard]] int32 GetCorner(int Face, int Vertex) const { return static_cast<int32>(Faces[Face * 3 + Vertex]); }
    };
    FTangentContext Context{.Mesh = Import.Mesh, .FileTangents = Import.FileTangents, .Faces = Faces};
    SMikkTSpaceInterface Interface{};
    Interface.m_getNumFaces = [](const SMikkTSpaceContext* Mikk)
    {
        return static_cast<const FTangentContext*>(Mikk->m_pUserData)->Faces.Num() / 3;
    };
    Interface.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, const int)
    {
        return 3;
    };
    Interface.m_getPosition = [](const SMikkTSpaceContext* Mikk, float Out[], const int Face, const int Vertex)
    {
        const FTangentContext& From = *static_cast<const FTangentContext*>(Mikk->m_pUserData);
        const FVector& Position = From.Mesh.Vertices[From.GetCorner(Face, Vertex)].Position;
        Out[0] = Position.X;
        Out[1] = Position.Y;
        Out[2] = Position.Z;
    };
    Interface.m_getNormal = [](const SMikkTSpaceContext* Mikk, float Out[], const int Face, const int Vertex)
    {
        const FTangentContext& From = *static_cast<const FTangentContext*>(Mikk->m_pUserData);
        const FVector& Normal = From.Mesh.Vertices[From.GetCorner(Face, Vertex)].Normal;
        Out[0] = Normal.X;
        Out[1] = Normal.Y;
        Out[2] = Normal.Z;
    };
    Interface.m_getTexCoord = [](const SMikkTSpaceContext* Mikk, float Out[], const int Face, const int Vertex)
    {
        const FTangentContext& From = *static_cast<const FTangentContext*>(Mikk->m_pUserData);
        const FVector2& Coordinate = From.Mesh.Vertices[From.GetCorner(Face, Vertex)].TextureCoordinate;
        // V runs down the image; a normal map's up is the image's top, so V is turned to run up
        Out[0] = Coordinate.X;
        Out[1] = 1.0f - Coordinate.Y;
    };
    Interface.m_setTSpaceBasic = [](const SMikkTSpaceContext* Mikk, const float Tangent[], const float Sign, const int Face, const int Vertex)
    {
        FTangentContext& Into = *static_cast<FTangentContext*>(Mikk->m_pUserData);
        const int32 Index = Into.GetCorner(Face, Vertex);
        if (Into.FileTangents[Index] == 0)
        {
            Into.Mesh.Tangents[Index] = {.Direction = FVector{Tangent[0], Tangent[1], Tangent[2]}.GetSafeNormal(), .Sign = Sign < 0.0f ? -1.0f : 1.0f};
        }
    };
    SMikkTSpaceContext Mikk{.m_pInterface = &Interface, .m_pUserData = &Context};
    if (genTangSpaceDefault(&Mikk) == 0)
    {
        Import.Mesh.Warnings.AddUnique(FString("The tangents for normal maps cannot be made; normal maps will look flat."));
    }
}

int32 FGltfFile::AddImage(FGltfImport& Import, const cgltf_texture_view& View, bool bSrgb, float Cutoff, FStringView Name)
{
    if (View.texture == nullptr)
    {
        return -1;
    }
    if (View.texture->image == nullptr)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The material '{}' has an image that is neither PNG nor JPEG, which is left out.", Name));
        return -1;
    }
    if (View.texcoord != 0)
    {
        Import.Mesh.Warnings.AddUnique(FString("Material feature ignored: second texture coordinates."));
    }
    if (View.has_transform != 0)
    {
        Import.Mesh.Warnings.AddUnique(FString("Material feature ignored: texture transforms."));
    }
    return Import.Mesh.Images.AddUnique(FMeshImage{.FileImage = static_cast<int32>(cgltf_image_index(Import.Data, View.texture->image)), .bSrgb = bSrgb, .Cutoff = Cutoff});
}

bool FGltfFile::ReadCells(const char* Extras, FMeshMaterial& Material)
{
    const auto SkipSpaces = [](const char* Text)
    {
        while (*Text == ' ' || *Text == '\t' || *Text == '\n' || *Text == '\r')
        {
            ++Text;
        }
        return Text;
    };

    // The extras are a JSON object; only its own key "Cells" counts, not the same text in a string value or a nested object
    const char* At = nullptr;
    int32 Depth = 0;
    for (const char* Scan = Extras; *Scan != '\0' && At == nullptr; ++Scan)
    {
        if (*Scan == '{' || *Scan == '[')
        {
            ++Depth;
        }
        else if (*Scan == '}' || *Scan == ']')
        {
            --Depth;
        }
        else if (*Scan == '"')
        {
            const char* const Start = Scan + 1;
            for (Scan = Start; *Scan != '"'; ++Scan)
            {
                if (*Scan == '\0')
                {
                    return true;
                }
                if (*Scan == '\\' && Scan[1] != '\0')
                {
                    ++Scan;
                }
            }
            const char* const After = SkipSpaces(Scan + 1);
            if (Depth == 1 && Scan - Start == 5 && std::strncmp(Start, "Cells", 5) == 0 && *After == ':')
            {
                At = After + 1;
            }
        }
    }
    if (At == nullptr)
    {
        return true;
    }

    // Its value is [Columns, Rows]
    long Counts[2] = {0, 0};
    for (int32 Index = 0; Index < 2; ++Index)
    {
        At = SkipSpaces(At);
        if (*At++ != (Index == 0 ? '[' : ','))
        {
            return false;
        }
        char* End = nullptr;
        Counts[Index] = std::strtol(At, &End, 10);
        if (End == At || Counts[Index] < 1 || Counts[Index] > 256)
        {
            return false;
        }
        At = End;
    }
    if (*SkipSpaces(At) != ']')
    {
        return false;
    }
    Material.CellColumns = static_cast<int32>(Counts[0]);
    Material.CellRows = static_cast<int32>(Counts[1]);
    return true;
}

TResult<FImage> FGltfFile::ReadImage(const cgltf_image& Image, FStringView Directory)
{
    if (Image.buffer_view != nullptr)
    {
        const uint8* const Bytes = static_cast<const uint8*>(cgltf_buffer_view_data(Image.buffer_view));
        if (Bytes == nullptr)
        {
            return MakeError("its data is missing.");
        }
        return FImageFile::Decode(TArrayView<const uint8>(Bytes, static_cast<int32>(Image.buffer_view->size)), Image.name != nullptr ? FStringView(Image.name) : FStringView("image"));
    }
    if (Image.uri == nullptr || FStringView(Image.uri).StartsWith("data:"))
    {
        return MakeError("it is stored as text inside the model, which is not read. Export images as separate files or into a .glb.");
    }

    // The file name may have escaped characters, such as %20 for a space
    const FStringView Uri(Image.uri);
    TArray<char> Decoding;
    for (int32 Character = 0; Character < Uri.Len(); ++Character)
    {
        Decoding.Add(Uri[Character]);
    }
    Decoding.Add('\0');
    cgltf_decode_uri(Decoding.GetData());
    return FImageFile::Load(FPath::Combine(Directory, FStringView(Decoding.GetData())));
}

TOptional<EMeshCollisionShape> FGltfFile::GetCollisionShape(FStringView Name)
{
    if (Name.StartsWith("COL_Box_", ECaseSensitivity::Insensitive))
    {
        return EMeshCollisionShape::Box;
    }
    if (Name.StartsWith("COL_Sphere_", ECaseSensitivity::Insensitive))
    {
        return EMeshCollisionShape::Sphere;
    }
    if (Name.StartsWith("COL_Capsule_", ECaseSensitivity::Insensitive))
    {
        return EMeshCollisionShape::Capsule;
    }
    if (Name.StartsWith("COL_Hull_", ECaseSensitivity::Insensitive))
    {
        return EMeshCollisionShape::Hull;
    }
    return {};
}

void FGltfFile::InvertAffine(const float (&Matrix)[16], float (&Out)[16])
{
    // The turn and scale by their cofactors over the determinant, then the place moved back by them; columns of four
    const auto At = [&Matrix](int32 Row, int32 Column) { return Matrix[Column * 4 + Row]; };
    const float Cofactors[3][3] = {
        {At(1, 1) * At(2, 2) - At(1, 2) * At(2, 1), At(1, 2) * At(2, 0) - At(1, 0) * At(2, 2), At(1, 0) * At(2, 1) - At(1, 1) * At(2, 0)},
        {At(0, 2) * At(2, 1) - At(0, 1) * At(2, 2), At(0, 0) * At(2, 2) - At(0, 2) * At(2, 0), At(0, 1) * At(2, 0) - At(0, 0) * At(2, 1)},
        {At(0, 1) * At(1, 2) - At(0, 2) * At(1, 1), At(0, 2) * At(1, 0) - At(0, 0) * At(1, 2), At(0, 0) * At(1, 1) - At(0, 1) * At(1, 0)},
    };
    const float Determinant = At(0, 0) * Cofactors[0][0] + At(0, 1) * Cofactors[0][1] + At(0, 2) * Cofactors[0][2];
    const float Scale = FMath::Abs(Determinant) > 1.0e-20f ? 1.0f / Determinant : 0.0f;
    for (int32 Row = 0; Row < 3; ++Row)
    {
        for (int32 Column = 0; Column < 3; ++Column)
        {
            Out[Column * 4 + Row] = Cofactors[Column][Row] * Scale;
        }
        Out[Row * 4 + 3] = 0.0f;
    }
    for (int32 Row = 0; Row < 3; ++Row)
    {
        Out[12 + Row] = -(Out[Row] * Matrix[12] + Out[4 + Row] * Matrix[13] + Out[8 + Row] * Matrix[14]);
    }
    Out[15] = 1.0f;
}

void FGltfFile::Multiply(const float (&Left)[16], const float (&Right)[16], float (&Out)[16])
{
    for (int32 Column = 0; Column < 4; ++Column)
    {
        for (int32 Row = 0; Row < 4; ++Row)
        {
            float Sum = 0.0f;
            for (int32 Inner = 0; Inner < 4; ++Inner)
            {
                Sum += Left[Inner * 4 + Row] * Right[Column * 4 + Inner];
            }
            Out[Column * 4 + Row] = Sum;
        }
    }
}

FTransform FGltfFile::ToEngineTransform(const float (&Matrix)[16])
{
    // The engine's axes are glTF's turned and mirrored: its X, Y and Z are glTF's Z, -X and Y
    const FVector Columns[3] = {
        ToEngine(Matrix[8], Matrix[9], Matrix[10], 1.0f),
        ToEngine(-Matrix[0], -Matrix[1], -Matrix[2], 1.0f),
        ToEngine(Matrix[4], Matrix[5], Matrix[6], 1.0f),
    };
    FVector Scale{Columns[0].Length(), Columns[1].Length(), Columns[2].Length()};
    if (FVector::DotProduct(Columns[0], FVector::CrossProduct(Columns[1], Columns[2])) < 0.0f)
    {
        Scale.X = -Scale.X;
    }
    FTransform Transform;
    Transform.Location = ToEngine(Matrix[12], Matrix[13], Matrix[14], CentimetersPerMeter);
    Transform.Scale = Scale;
    if (FMath::Abs(Scale.X) < 1.0e-12f || FMath::Abs(Scale.Y) < 1.0e-12f || FMath::Abs(Scale.Z) < 1.0e-12f)
    {
        return Transform;
    }

    // The rotation from the matrix's columns without their scale: element (Row, Column)
    const FVector X = Columns[0] / Scale.X;
    const FVector Y = Columns[1] / Scale.Y;
    const FVector Z = Columns[2] / Scale.Z;
    const float Trace = X.X + Y.Y + Z.Z;
    FQuat Rotation;
    if (Trace > 0.0f)
    {
        const float S = std::sqrt(Trace + 1.0f) * 2.0f;
        Rotation = {(Y.Z - Z.Y) / S, (Z.X - X.Z) / S, (X.Y - Y.X) / S, 0.25f * S};
    }
    else if (X.X > Y.Y && X.X > Z.Z)
    {
        const float S = std::sqrt(1.0f + X.X - Y.Y - Z.Z) * 2.0f;
        Rotation = {0.25f * S, (Y.X + X.Y) / S, (Z.X + X.Z) / S, (Y.Z - Z.Y) / S};
    }
    else if (Y.Y > Z.Z)
    {
        const float S = std::sqrt(1.0f + Y.Y - X.X - Z.Z) * 2.0f;
        Rotation = {(Y.X + X.Y) / S, 0.25f * S, (Z.Y + Y.Z) / S, (Z.X - X.Z) / S};
    }
    else
    {
        const float S = std::sqrt(1.0f + Z.Z - X.X - Y.Y) * 2.0f;
        Rotation = {(Z.X + X.Z) / S, (Z.Y + Y.Z) / S, 0.25f * S, (X.Y - Y.X) / S};
    }
    Transform.Rotation = Rotation.GetNormalized();
    return Transform;
}

FVector FGltfFile::ToEngine(float X, float Y, float Z, float Scale)
{
    // glTF: +Z forward, -X right, +Y up
    return {Z * Scale, -X * Scale, Y * Scale};
}
