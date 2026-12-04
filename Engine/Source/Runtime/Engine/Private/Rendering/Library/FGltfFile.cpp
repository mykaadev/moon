#include "Rendering/Library/FGltfFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Rendering/Library/FImageFile.h"

#include <cgltf.h>

#include <cmath>

// Messages about reading models
static constexpr FLogCategory LogMesh{"Mesh"};

// Centimeters in one of glTF's meters
static constexpr float CentimetersPerMeter = 100.0f;

// glTF gives emission in watts per square meter per steradian; lumens per watt at the eye's peak
static constexpr float LumensPerWatt = 683.0f;

TResult<FMeshData> FGltfFile::Load(FStringView FilePath)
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

    FMeshData Mesh;
    AddMaterials(*Data, FilePath, Mesh);
    const cgltf_scene* const Scene = Data->scene != nullptr ? Data->scene : (Data->scenes_count > 0 ? &Data->scenes[0] : nullptr);
    TResult<void> Result;
    if (Scene != nullptr)
    {
        for (cgltf_size Index = 0; Index < Scene->nodes_count && Result.IsOk(); ++Index)
        {
            Result = AddNode(*Data, *Scene->nodes[Index], Mesh);
        }
    }
    cgltf_free(Data);
    if (Result.IsError())
    {
        return MakeError("The glTF model '{}': {}", FilePath, Result.GetError().Message);
    }
    if (Mesh.Indices.IsEmpty())
    {
        return MakeError("The glTF model '{}' has no triangles.", FilePath);
    }

    Mesh.BoundsMin = Mesh.Vertices[0].Position;
    Mesh.BoundsMax = Mesh.Vertices[0].Position;
    for (const FMeshVertex& Vertex : Mesh.Vertices)
    {
        Mesh.BoundsMin = {FMath::Min(Mesh.BoundsMin.X, Vertex.Position.X), FMath::Min(Mesh.BoundsMin.Y, Vertex.Position.Y), FMath::Min(Mesh.BoundsMin.Z, Vertex.Position.Z)};
        Mesh.BoundsMax = {FMath::Max(Mesh.BoundsMax.X, Vertex.Position.X), FMath::Max(Mesh.BoundsMax.Y, Vertex.Position.Y), FMath::Max(Mesh.BoundsMax.Z, Vertex.Position.Z)};
    }
    return Mesh;
}

TResult<void> FGltfFile::AddNode(const cgltf_data& Data, const cgltf_node& Node, FMeshData& Mesh)
{
    if (Node.mesh != nullptr)
    {
        float World[16];
        cgltf_node_transform_world(&Node, World);
        for (cgltf_size Index = 0; Index < Node.mesh->primitives_count; ++Index)
        {
            if (const TResult<void> Added = AddPrimitive(Data, Node.mesh->primitives[Index], World, Mesh); Added.IsError())
            {
                return Added;
            }
        }
    }
    for (cgltf_size Index = 0; Index < Node.children_count; ++Index)
    {
        if (const TResult<void> Added = AddNode(Data, *Node.children[Index], Mesh); Added.IsError())
        {
            return Added;
        }
    }
    return {};
}

TResult<void> FGltfFile::AddPrimitive(const cgltf_data& Data, const cgltf_primitive& Primitive, const float (&World)[16], FMeshData& Mesh)
{
    if (Primitive.type != cgltf_primitive_type_triangles)
    {
        return {};
    }
    const cgltf_accessor* Positions = nullptr;
    const cgltf_accessor* Normals = nullptr;
    const cgltf_accessor* Coordinates = nullptr;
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
    }
    if (Positions == nullptr)
    {
        return MakeError("a primitive has no positions.");
    }

    // Corners, moved by the node: positions by the whole matrix, normals by its turning part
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
        const float Moved[3] = {
            World[0] * Position[0] + World[4] * Position[1] + World[8] * Position[2] + World[12],
            World[1] * Position[0] + World[5] * Position[1] + World[9] * Position[2] + World[13],
            World[2] * Position[0] + World[6] * Position[1] + World[10] * Position[2] + World[14],
        };
        const float Turned[3] = {
            World[0] * Normal[0] + World[4] * Normal[1] + World[8] * Normal[2],
            World[1] * Normal[0] + World[5] * Normal[1] + World[9] * Normal[2],
            World[2] * Normal[0] + World[6] * Normal[1] + World[10] * Normal[2],
        };
        Mesh.Vertices.Add({.Position = ToEngine(Moved[0], Moved[1], Moved[2], CentimetersPerMeter),
            .Normal = ToEngine(Turned[0], Turned[1], Turned[2], 1.0f).GetSafeNormal(),
            .TextureCoordinate = {Coordinate[0], Coordinate[1]}});
    }

    FMeshSection Section;
    Section.FirstIndex = static_cast<uint32>(Mesh.Indices.Num());
    Section.Material = Primitive.material != nullptr ? static_cast<int32>(cgltf_material_index(&Data, Primitive.material)) : Mesh.Materials.Num() - 1;
    const int32 IndexCount = Primitive.indices != nullptr ? static_cast<int32>(Primitive.indices->count) : Count;
    for (int32 Index = 0; Index < IndexCount; ++Index)
    {
        const cgltf_size Corner = Primitive.indices != nullptr ? cgltf_accessor_read_index(Primitive.indices, static_cast<cgltf_size>(Index)) : static_cast<cgltf_size>(Index);
        if (Corner >= static_cast<cgltf_size>(Count))
        {
            return MakeError("a primitive names a corner it does not have.");
        }
        Mesh.Indices.Add(static_cast<uint32>(FirstVertex) + static_cast<uint32>(Corner));
    }
    Section.IndexCount = static_cast<uint32>(Mesh.Indices.Num()) - Section.FirstIndex;

    // Without normals, each corner takes the average facing of its triangles
    if (Normals == nullptr)
    {
        for (int32 Index = FirstVertex; Index < Mesh.Vertices.Num(); ++Index)
        {
            Mesh.Vertices[Index].Normal = FVector::Zero();
        }
        for (uint32 Index = Section.FirstIndex; Index + 2 < Section.FirstIndex + Section.IndexCount; Index += 3)
        {
            FMeshVertex& A = Mesh.Vertices[static_cast<int32>(Mesh.Indices[static_cast<int32>(Index)])];
            FMeshVertex& B = Mesh.Vertices[static_cast<int32>(Mesh.Indices[static_cast<int32>(Index + 1)])];
            FMeshVertex& C = Mesh.Vertices[static_cast<int32>(Mesh.Indices[static_cast<int32>(Index + 2)])];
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
    Mesh.Sections.Add(Section);
    return {};
}

void FGltfFile::AddMaterials(const cgltf_data& Data, FStringView FilePath, FMeshData& Mesh)
{
    // Images first, so materials can name them; one that cannot be read is left empty
    const FString Directory = FPath::GetDirectory(FilePath);
    for (cgltf_size Index = 0; Index < Data.images_count; ++Index)
    {
        const cgltf_image& Image = Data.images[Index];
        const FString Name = Image.name != nullptr ? FString(Image.name) : FString::Format("image {}", Index);
        TResult<FImage> Decoded = MakeError("it is not stored in a way the engine reads.");
        if (Image.buffer_view != nullptr)
        {
            const uint8* const Bytes = static_cast<const uint8*>(cgltf_buffer_view_data(Image.buffer_view));
            Decoded = Bytes != nullptr ? FImageFile::DecodePng(TArrayView<const uint8>(Bytes, static_cast<int32>(Image.buffer_view->size)), Name) : TResult<FImage>(MakeError("its data is missing."));
        }
        else if (Image.uri != nullptr && !FStringView(Image.uri).StartsWith("data:"))
        {
            // The file name may have escaped characters, such as %20 for a space
            const FStringView Uri(Image.uri);
            TArray<char> Decoding;
            Decoding.Reserve(Uri.Len() + 1);
            for (int32 Character = 0; Character < Uri.Len(); ++Character)
            {
                Decoding.Add(Uri[Character]);
            }
            Decoding.Add('\0');
            cgltf_decode_uri(Decoding.GetData());
            Decoded = FImageFile::LoadPng(FPath::Combine(Directory, FStringView(Decoding.GetData())));
        }
        if (Decoded.IsError())
        {
            FLog::Warning(LogMesh, "The glTF model '{}' draws without its image {}: {}", FilePath, Name, Decoded.GetError().Message);
            Mesh.Images.Add(FImage());
        }
        else
        {
            Mesh.Images.Add(Decoded.StealValue());
        }
    }

    for (cgltf_size Index = 0; Index < Data.materials_count; ++Index)
    {
        const cgltf_material& Source = Data.materials[Index];
        FMeshMaterial Material;
        if (Source.has_pbr_metallic_roughness)
        {
            const cgltf_pbr_metallic_roughness& Pbr = Source.pbr_metallic_roughness;
            Material.BaseColor = {Pbr.base_color_factor[0], Pbr.base_color_factor[1], Pbr.base_color_factor[2], Pbr.base_color_factor[3]};
            Material.Metallic = Pbr.metallic_factor;
            Material.Roughness = Pbr.roughness_factor;
            if (Pbr.base_color_texture.texture != nullptr && Pbr.base_color_texture.texture->image != nullptr)
            {
                const int32 Image = static_cast<int32>(cgltf_image_index(&Data, Pbr.base_color_texture.texture->image));
                Material.BaseColorImage = Mesh.Images[Image].Pixels.IsEmpty() ? -1 : Image;
            }
        }
        const float Strength = (Source.has_emissive_strength ? Source.emissive_strength.emissive_strength : 1.0f) * LumensPerWatt;
        Material.Emissive = {Source.emissive_factor[0] * Strength, Source.emissive_factor[1] * Strength, Source.emissive_factor[2] * Strength, 0.0f};
        Mesh.Materials.Add(Material);
    }

    // The material of primitives that name none
    Mesh.Materials.Add(FMeshMaterial());
}

FVector FGltfFile::ToEngine(float X, float Y, float Z, float Scale)
{
    // glTF: +Z forward, -X right, +Y up
    return {Z * Scale, -X * Scale, Y * Scale};
}
