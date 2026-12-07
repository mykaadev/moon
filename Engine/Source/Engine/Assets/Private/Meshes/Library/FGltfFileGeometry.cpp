#include "Meshes/Library/FGltfFile.h"

#include "Meshes/Library/FGltfImport.h"

#include <cgltf.h>
#include <mikktspace.h>

TResult<void> FGltfFile::AddPrimitive(FGltfImport& Import, const cgltf_primitive& Primitive, const FMatrix44& World,
    int32 Lod, int32 Part, FStringView Name)
{
    FMeshData& Mesh = Import.Mesh;
    if (Primitive.type != cgltf_primitive_type_triangles)
    {
        Mesh.Warnings.AddUnique(FString::Format("The node '{}' has points or lines, which are left out.", Name));
        return {};
    }
    const FGltfAttributes Attributes = FindAttributes(Primitive);
    if (Attributes.Positions == nullptr)
    {
        Mesh.Warnings.AddUnique(
            FString::Format("The node '{}' has triangles without positions, which are left out.", Name));
        return {};
    }
    const int32 Material = Primitive.material != nullptr
        ? static_cast<int32>(cgltf_material_index(Import.Data, Primitive.material))
        : Mesh.Materials.Num() - 1;
    const FMeshMaterial& Painted = Mesh.Materials[Material];
    const bool bImages = Painted.BaseColorImage >= 0 || Painted.MetalRoughImage >= 0 || Painted.NormalImage >= 0
        || Painted.OcclusionImage >= 0 || Painted.EmissiveImage >= 0;
    if (Attributes.Coordinates == nullptr && bImages)
    {
        Mesh.Warnings.AddUnique(FString::Format(
            "The node '{}' has a material with images but no texture coordinates; it draws without them.", Name));
    }

    FGltfRun Run{.Lod = Lod,
        .Material = Material,
        .Part = Part,
        .FirstVertex = Mesh.Vertices.Num(),
        .VertexCount = static_cast<int32>(Attributes.Positions->count)};
    AddVertices(Import, Attributes, World);
    if (const TResult<void> Added = AddTriangles(Primitive, World, Run, Name); Added.IsError())
    {
        return Added;
    }
    if (Attributes.Normals == nullptr)
    {
        AverageNormals(Mesh, Run);
    }
    Import.Runs.Add(MoveTemp(Run));
    return {};
}

FGltfAttributes FGltfFile::FindAttributes(const cgltf_primitive& Primitive)
{
    FGltfAttributes Attributes;
    for (cgltf_size Index = 0; Index < Primitive.attributes_count; ++Index)
    {
        const cgltf_attribute& Attribute = Primitive.attributes[Index];
        switch (Attribute.type)
        {
        case cgltf_attribute_type_position: Attributes.Positions = Attribute.data; break;
        case cgltf_attribute_type_normal:   Attributes.Normals = Attribute.data; break;
        case cgltf_attribute_type_tangent:  Attributes.Tangents = Attribute.data; break;
        case cgltf_attribute_type_texcoord:
            Attributes.Coordinates = Attribute.index == 0 ? Attribute.data : Attributes.Coordinates;
            break;
        default: break;
        }
    }
    return Attributes;
}

void FGltfFile::AddVertices(FGltfImport& Import, const FGltfAttributes& Attributes, const FMatrix44& World)
{
    // Positions and tangents move with the node's matrix; normals with its inverse transpose,
    // whose columns are the cross products of the matrix's columns over its determinant
    const FVector Columns[3] = {World.GetColumn(0), World.GetColumn(1), World.GetColumn(2)};
    const FVector Cofactors[3] = {FVector::CrossProduct(Columns[1], Columns[2]),
        FVector::CrossProduct(Columns[2], Columns[0]), FVector::CrossProduct(Columns[0], Columns[1])};
    const float Side = GetDeterminant(World) < 0.0f ? -1.0f : 1.0f;
    const cgltf_size Count = Attributes.Positions->count;
    for (cgltf_size Index = 0; Index < Count; ++Index)
    {
        float Position[3] = {};
        float Normal[3] = {0.0f, 1.0f, 0.0f};
        float Coordinate[2] = {};
        cgltf_accessor_read_float(Attributes.Positions, Index, Position, 3);
        if (Attributes.Normals != nullptr)
        {
            cgltf_accessor_read_float(Attributes.Normals, Index, Normal, 3);
        }
        if (Attributes.Coordinates != nullptr)
        {
            cgltf_accessor_read_float(Attributes.Coordinates, Index, Coordinate, 2);
        }
        const FVector Moved =
            Columns[0] * Position[0] + Columns[1] * Position[1] + Columns[2] * Position[2] + World.GetColumn(3);
        const FVector Turned = (Cofactors[0] * Normal[0] + Cofactors[1] * Normal[1] + Cofactors[2] * Normal[2]) * Side;
        Import.Mesh.Vertices.Add({.Position = ToEngine(Moved, CentimetersPerMeter),
            .Normal = ToEngine(Turned, 1.0f).GetSafeNormal(),
            .TextureCoordinate = {Coordinate[0], Coordinate[1]}});
        if (!Import.bTangents)
        {
            continue;
        }

        // The engine's axes mirror glTF's, which turns the tangent's sign around, as a mirrored node does
        float Tangent[4] = {1.0f, 0.0f, 0.0f, 1.0f};
        if (Attributes.Tangents != nullptr)
        {
            cgltf_accessor_read_float(Attributes.Tangents, Index, Tangent, 4);
        }
        const FVector Along = Columns[0] * Tangent[0] + Columns[1] * Tangent[1] + Columns[2] * Tangent[2];
        Import.Mesh.Tangents.Add(
            {.Direction = ToEngine(Along, 1.0f).GetSafeNormal(), .Sign = Tangent[3] < 0.0f ? Side : -Side});
        Import.FileTangents.Add(Attributes.Tangents != nullptr ? 1 : 0);
    }
}

TResult<void> FGltfFile::AddTriangles(
    const cgltf_primitive& Primitive, const FMatrix44& World, FGltfRun& Run, FStringView Name)
{
    // A mirrored node turns its triangles around, so their front still faces the way their normals do
    const bool bMirrored = GetDeterminant(World) < 0.0f;
    const int32 IndexCount =
        Primitive.indices != nullptr ? static_cast<int32>(Primitive.indices->count) : Run.VertexCount;
    for (int32 Index = 0; Index + 2 < IndexCount; Index += 3)
    {
        uint32 Triangle[3];
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const cgltf_size At = static_cast<cgltf_size>(Index + Corner);
            const cgltf_size Read =
                Primitive.indices != nullptr ? cgltf_accessor_read_index(Primitive.indices, At) : At;
            if (Read >= static_cast<cgltf_size>(Run.VertexCount))
            {
                return MakeError("the node '{}' names a corner it does not have.", Name);
            }
            Triangle[Corner] = static_cast<uint32>(Run.FirstVertex) + static_cast<uint32>(Read);
        }
        Run.Indices.Add(Triangle[0]);
        Run.Indices.Add(bMirrored ? Triangle[2] : Triangle[1]);
        Run.Indices.Add(bMirrored ? Triangle[1] : Triangle[2]);
    }
    return {};
}

void FGltfFile::AverageNormals(FMeshData& Mesh, const FGltfRun& Run)
{
    const int32 End = Run.FirstVertex + Run.VertexCount;
    for (int32 Index = Run.FirstVertex; Index < End; ++Index)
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
    for (int32 Index = Run.FirstVertex; Index < End; ++Index)
    {
        Mesh.Vertices[Index].Normal = Mesh.Vertices[Index].Normal.GetSafeNormal();
    }
}

void FGltfFile::AddSections(FGltfImport& Import)
{
    FMeshData& Mesh = Import.Mesh;
    Import.Runs.StableSort([](const FGltfRun& Left, const FGltfRun& Right)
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
    for (const FGltfRun& Run : Import.Runs)
    {
        if (Run.Indices.IsEmpty())
        {
            continue;
        }
        const bool bNewSection = Mesh.Sections.IsEmpty() || Mesh.Sections.Last().Lod != Run.Lod
            || Mesh.Sections.Last().Part != Run.Part || Mesh.Sections.Last().Material != Run.Material;
        if (bNewSection)
        {
            Mesh.Sections.Add({.FirstIndex = static_cast<uint32>(Mesh.Indices.Num()),
                .Material = Run.Material,
                .Lod = Run.Lod,
                .Part = Run.Part});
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
    const TArray<uint32>& Indices = Import.Mesh.Indices;
    for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
    {
        const uint32 A = Indices[Index];
        const uint32 B = Indices[Index + 1];
        const uint32 C = Indices[Index + 2];
        const TArray<uint8>& Given = Import.FileTangents;
        if (Given[static_cast<int32>(A)] == 0 || Given[static_cast<int32>(B)] == 0 || Given[static_cast<int32>(C)] == 0)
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

        /** The context MikkTSpace hands back */
        [[nodiscard]] static FTangentContext& From(const SMikkTSpaceContext* Mikk)
        {
            return *static_cast<FTangentContext*>(Mikk->m_pUserData);
        }

        /** The corner Vertex of the triangle Face */
        [[nodiscard]] FMeshVertex& GetCorner(int Face, int Vertex) const
        {
            return Mesh.Vertices[static_cast<int32>(Faces[Face * 3 + Vertex])];
        }
    };
    FTangentContext Context{.Mesh = Import.Mesh, .FileTangents = Import.FileTangents, .Faces = Faces};
    SMikkTSpaceInterface Interface{};
    Interface.m_getNumFaces = [](const SMikkTSpaceContext* Mikk)
    {
        return FTangentContext::From(Mikk).Faces.Num() / 3;
    };
    Interface.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, const int)
    {
        return 3;
    };
    Interface.m_getPosition = [](const SMikkTSpaceContext* Mikk, float Out[], const int Face, const int Vertex)
    {
        const FVector& Position = FTangentContext::From(Mikk).GetCorner(Face, Vertex).Position;
        Out[0] = Position.X;
        Out[1] = Position.Y;
        Out[2] = Position.Z;
    };
    Interface.m_getNormal = [](const SMikkTSpaceContext* Mikk, float Out[], const int Face, const int Vertex)
    {
        const FVector& Normal = FTangentContext::From(Mikk).GetCorner(Face, Vertex).Normal;
        Out[0] = Normal.X;
        Out[1] = Normal.Y;
        Out[2] = Normal.Z;
    };
    Interface.m_getTexCoord = [](const SMikkTSpaceContext* Mikk, float Out[], const int Face, const int Vertex)
    {
        // V runs down the image; a normal map's up is the image's top, so V is turned to run up
        const FVector2& Coordinate = FTangentContext::From(Mikk).GetCorner(Face, Vertex).TextureCoordinate;
        Out[0] = Coordinate.X;
        Out[1] = 1.0f - Coordinate.Y;
    };
    Interface.m_setTSpaceBasic =
        [](const SMikkTSpaceContext* Mikk, const float Tangent[], const float Sign, const int Face, const int Vertex)
    {
        FTangentContext& Into = FTangentContext::From(Mikk);
        const int32 Index = static_cast<int32>(Into.Faces[Face * 3 + Vertex]);
        if (Into.FileTangents[Index] == 0)
        {
            Into.Mesh.Tangents[Index] = {.Direction = FVector{Tangent[0], Tangent[1], Tangent[2]}.GetSafeNormal(),
                .Sign = Sign < 0.0f ? -1.0f : 1.0f};
        }
    };
    SMikkTSpaceContext Mikk{.m_pInterface = &Interface, .m_pUserData = &Context};
    if (genTangSpaceDefault(&Mikk) == 0)
    {
        Import.Mesh.Warnings.AddUnique(
            FString("The tangents for normal maps cannot be made; normal maps will look flat."));
    }
}
