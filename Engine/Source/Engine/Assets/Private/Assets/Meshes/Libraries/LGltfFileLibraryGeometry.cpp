#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"

#include "Assets/Meshes/Types/FGltfImport.h"

#include <cgltf.h>
#include <mikktspace.h>

TResult<void> LGltfReaderLibrary::AddPrimitive(FGltfImport& Import, const cgltf_primitive& Primitive, const FGltfPlace& Place,
    FStringView Name)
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

    FGltfRun Run;
    Run.Material = Material;
    Run.Part = Place.Part;
    Run.FirstVertex = Mesh.Vertices.Num();
    Run.VertexCount = static_cast<int32>(Attributes.Positions->count);
    AddVertices(Import, Attributes, Place.World);
    if (Import.bBones)
    {
        if (Place.Skin != nullptr)
        {
            AddWeights(Import, Primitive, *Place.Skin, Run.VertexCount, Name);
        }
        else if (Place.Part >= 0)
        {
            Mesh.Weights.SetNum(Mesh.Vertices.Num());
        }
        else
        {
            AddRigidWeights(Import, Place.Node, Place.World, Run.VertexCount);
        }
    }
    ENGINE_RETURN_IF_ERROR(AddTriangles(Primitive, Place.World, Run, Name));
    if (Attributes.Normals == nullptr)
    {
        AverageNormals(Mesh, Run);
    }
    Import.Runs.Add(MoveTemp(Run));
    return {};
}

FGltfAttributes LGltfReaderLibrary::FindAttributes(const cgltf_primitive& Primitive)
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

void LGltfReaderLibrary::AddVertices(FGltfImport& Import, const FGltfAttributes& Attributes, const FMatrix44& World)
{
    // Positions and tangents move with the node's matrix; normals with its normal matrix
    const FVector Columns[3] = {World.GetColumn(0), World.GetColumn(1), World.GetColumn(2)};
    const FMatrix44 NormalMatrix = World.GetNormalMatrix();
    const FVector NormalAxes[3] = {NormalMatrix.GetColumn(0), NormalMatrix.GetColumn(1), NormalMatrix.GetColumn(2)};
    const float Side = World.GetDeterminant3() < 0.0f ? -1.0f : 1.0f;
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
        const FVector Turned = NormalAxes[0] * Normal[0] + NormalAxes[1] * Normal[1] + NormalAxes[2] * Normal[2];
        FMeshVertex Vertex;
        Vertex.Position = ToEngine(Moved, Import.UnitsPerMeter);
        Vertex.Normal = ToEngine(Turned, 1.0f).GetSafeNormal();
        Vertex.TextureCoordinate = FVector2(Coordinate[0], Coordinate[1]);
        Import.Mesh.Vertices.Add(Vertex);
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
        FMeshTangent VertexTangent;
        VertexTangent.Direction = ToEngine(Along, 1.0f).GetSafeNormal();
        VertexTangent.Sign = Tangent[3] < 0.0f ? Side : -Side;
        Import.Mesh.Tangents.Add(VertexTangent);
        Import.FileTangents.Add(Attributes.Tangents != nullptr ? 1 : 0);
    }
}

TResult<void> LGltfReaderLibrary::AddTriangles(
    const cgltf_primitive& Primitive, const FMatrix44& World, FGltfRun& Run, FStringView Name)
{
    // A mirrored node turns its triangles around, so their front still faces the way their normals do
    const bool bMirrored = World.GetDeterminant3() < 0.0f;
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

void LGltfReaderLibrary::AverageNormals(FMeshData& Mesh, const FGltfRun& Run)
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

void LGltfReaderLibrary::AddSections(FGltfImport& Import)
{
    FMeshData& Mesh = Import.Mesh;
    Import.Runs.StableSort([](const FGltfRun& Left, const FGltfRun& Right)
    {
        return Left.Part != Right.Part ? Left.Part < Right.Part : Left.Material < Right.Material;
    });

    // The corners move into the same order
    TArray<FMeshVertex> Vertices;
    TArray<FMeshTangent> Tangents;
    TArray<uint8> FileTangents;
    TArray<FMeshWeights> Weights;
    Vertices.Reserve(Mesh.Vertices.Num());
    for (const FGltfRun& Run : Import.Runs)
    {
        if (Run.Indices.IsEmpty())
        {
            continue;
        }
        const bool bNewSection = Mesh.Sections.IsEmpty() || Mesh.Sections.Last().Part != Run.Part
            || Mesh.Sections.Last().Material != Run.Material;
        if (bNewSection)
        {
            FMeshSection Section;
            Section.FirstIndex = static_cast<uint32>(Mesh.Indices.Num());
            Section.Material = Run.Material;
            Section.Part = Run.Part;
            Mesh.Sections.Add(Section);
        }
        const uint32 NewFirst = static_cast<uint32>(Vertices.Num());
        for (int32 Vertex = Run.FirstVertex; Vertex < Run.FirstVertex + Run.VertexCount; ++Vertex)
        {
            Vertices.Add(Mesh.Vertices[Vertex]);
            if (Import.bBones)
            {
                Weights.Add(Mesh.Weights[Vertex]);
            }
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
    Mesh.Weights = MoveTemp(Weights);
    Import.FileTangents = MoveTemp(FileTangents);
}

void LGltfReaderLibrary::MakeTangents(FGltfImport& Import)
{
    FGltfTangents Tangents(Import.Mesh, Import.FileTangents, FGltfTangents::FindFaces(Import));
    if (Tangents.Faces.IsEmpty())
    {
        return;
    }
    SMikkTSpaceInterface Interface;
    Interface.m_getNumFaces = &FGltfTangents::GetFaceCount;
    Interface.m_getNumVerticesOfFace = &FGltfTangents::GetCornerCount;
    Interface.m_getPosition = &FGltfTangents::GetPosition;
    Interface.m_getNormal = &FGltfTangents::GetNormal;
    Interface.m_getTexCoord = &FGltfTangents::GetTextureCoordinate;
    Interface.m_setTSpaceBasic = &FGltfTangents::SetTangent;
    SMikkTSpaceContext Mikk;
    Mikk.m_pInterface = &Interface;
    Mikk.m_pUserData = &Tangents;
    if (genTangSpaceDefault(&Mikk) == 0)
    {
        Import.Mesh.Warnings.AddUnique("The tangents for normal maps cannot be made; normal maps will look flat.");
    }
}

FMeshVertex& FGltfTangents::GetCorner(int Face, int Vertex) const
{
    return Mesh.Vertices[static_cast<int32>(Faces[Face * 3 + Vertex])];
}

TArray<uint32> FGltfTangents::FindFaces(const FGltfImport& Import)
{
    // MikkTSpace wants right-handed faces, so each triangle's last two corners swap
    TArray<uint32> Faces;
    const TArray<uint32>& Indices = Import.Mesh.Indices;
    const TArray<uint8>& Given = Import.FileTangents;
    for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
    {
        const uint32 A = Indices[Index];
        const uint32 B = Indices[Index + 1];
        const uint32 C = Indices[Index + 2];
        if (Given[static_cast<int32>(A)] == 0 || Given[static_cast<int32>(B)] == 0 || Given[static_cast<int32>(C)] == 0)
        {
            Faces.Add(A);
            Faces.Add(C);
            Faces.Add(B);
        }
    }
    return Faces;
}

FGltfTangents& FGltfTangents::From(const SMikkTSpaceContext* Mikk)
{
    return *static_cast<FGltfTangents*>(Mikk->m_pUserData);
}

int FGltfTangents::GetFaceCount(const SMikkTSpaceContext* Mikk)
{
    return From(Mikk).Faces.Num() / 3;
}

int FGltfTangents::GetCornerCount(const SMikkTSpaceContext*, int)
{
    return 3;
}

void FGltfTangents::GetPosition(const SMikkTSpaceContext* Mikk, float Out[], int Face, int Vertex)
{
    const FVector& Position = From(Mikk).GetCorner(Face, Vertex).Position;
    Out[0] = Position.X;
    Out[1] = Position.Y;
    Out[2] = Position.Z;
}

void FGltfTangents::GetNormal(const SMikkTSpaceContext* Mikk, float Out[], int Face, int Vertex)
{
    const FVector& Normal = From(Mikk).GetCorner(Face, Vertex).Normal;
    Out[0] = Normal.X;
    Out[1] = Normal.Y;
    Out[2] = Normal.Z;
}

void FGltfTangents::GetTextureCoordinate(const SMikkTSpaceContext* Mikk, float Out[], int Face, int Vertex)
{
    // V runs down the image; a normal map's up is the image's top, so V is turned to run up
    const FVector2& Coordinate = From(Mikk).GetCorner(Face, Vertex).TextureCoordinate;
    Out[0] = Coordinate.X;
    Out[1] = 1.0f - Coordinate.Y;
}

void FGltfTangents::SetTangent(const SMikkTSpaceContext* Mikk, const float Tangent[], float Sign, int Face, int Vertex)
{
    FGltfTangents& Into = From(Mikk);
    const int32 Index = static_cast<int32>(Into.Faces[Face * 3 + Vertex]);
    if (Into.FileTangents[Index] == 0)
    {
        FMeshTangent Made;
        Made.Direction = FVector(Tangent[0], Tangent[1], Tangent[2]).GetSafeNormal();
        Made.Sign = Sign < 0.0f ? -1.0f : 1.0f;
        Into.Mesh.Tangents[Index] = Made;
    }
}
