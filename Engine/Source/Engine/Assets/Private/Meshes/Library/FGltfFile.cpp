#include "Meshes/Library/FGltfFile.h"

#include "Assets/Library/FAssetFile.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImages.h"
#include "Meshes/Library/FGltfImport.h"
#include "Meshes/Library/FMeshes.h"
#include "Profiling/MTraceScope.h"

#include <cgltf.h>

TResult<FMeshData> FGltfFile::Load(FStringView FilePath, float Scale)
{
    ENGINE_TRACE_SCOPE("Gltf.Load");
    MGltfData Data;
    ENGINE_RETURN_IF_ERROR(Data.Open(FilePath));
    FGltfImport Import;
    Import.Data = &Data.Get();
    Import.UnitsPerMeter = FGltfImport::CentimetersPerMeter * Scale;
    FGltfReader::AddMaterials(Import);
    const cgltf_scene* const Scene = Data.Get().scene != nullptr
        ? Data.Get().scene
        : (Data.Get().scenes_count > 0 ? &Data.Get().scenes[0] : nullptr);
    for (cgltf_size Index = 0; Scene != nullptr && Index < Scene->nodes_count; ++Index)
    {
        if (TResult<void> Added = FGltfReader::AddNode(Import, *Scene->nodes[Index], -1, 0, -1, {}); Added.IsError())
        {
            return MakeError("The glTF model '{}': {}", FilePath, Added.GetError().Message);
        }
    }

    FGltfReader::CloseLodGaps(Import);
    FGltfReader::AddSections(Import);
    if (Import.bTangents)
    {
        FGltfReader::MakeTangents(Import);
    }
    FMeshes::Finish(Import.Mesh);
    if (FMeshes::GetFullTriangles(Import.Mesh).IsEmpty() && Import.Mesh.Parts.IsEmpty())
    {
        return MakeError("The glTF model '{}' has no triangles.", FilePath);
    }
    return MoveTemp(Import.Mesh);
}

TResult<TArray<FImage>> FGltfFile::LoadImages(
    FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings)
{
    ENGINE_TRACE_SCOPE("Gltf.LoadImages");
    MGltfData File;
    ENGINE_RETURN_IF_ERROR(File.Open(FilePath));
    const cgltf_data& Data = File.Get();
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
        TResult<FImage> Decoded = FGltfReader::ReadImage(Data.images[FileImage], Directory);
        if (Decoded.IsError())
        {
            const char* const Name = Data.images[FileImage].name;
            const FString Named = Name != nullptr ? FString(Name) : FString::Format("image {}", FileImage);
            OutWarnings.AddUnique(
                FString::Format("The {} cannot be read, so it is left out: {}", Named, Decoded.GetError().Message));
            continue;
        }
        Images[Index] = Decoded.StealValue();
        Images[Index].bSrgb = MeshImages[Index].bSrgb;
        if (const TResult<void> Made = FImages::MakeMips(Images[Index], MeshImages[Index].Cutoff); Made.IsError())
        {
            OutWarnings.Add(
                FString::Format("The smaller sizes of image {} cannot be made: {}", Index, Made.GetError().Message));
        }
    }
    return Images;
}

MGltfData::~MGltfData()
{
    cgltf_free(Data);
}

TResult<void> MGltfData::Open(FStringView FilePath)
{
    // The bytes stay while the parse points into them; an asset file holds the model's file
    const FString Path(FilePath);
    TResult<TArray<uint8>> Read = FAssetFile::ReadBytes(FilePath);
    ENGINE_RETURN_IF_ERROR(Read);
    Bytes = Read.StealValue();
    cgltf_options Options = cgltf_options();
    if (cgltf_parse(&Options, Bytes.GetData(), static_cast<cgltf_size>(Bytes.Num()), &Data) != cgltf_result_success)
    {
        return MakeError("Cannot read the glTF model '{}'.", FilePath);
    }
    if (cgltf_load_buffers(&Options, Data, Path.GetCStr()) != cgltf_result_success)
    {
        return MakeError("Cannot read the data files of the glTF model '{}'.", FilePath);
    }
    return {};
}

void FGltfReader::CloseLodGaps(FGltfImport& Import)
{
    for (int32 Lod = 1; (Import.LodMask >> Lod) != 0; ++Lod)
    {
        if ((Import.LodMask & (1u << Lod)) == 0)
        {
            Import.Mesh.Warnings.AddUnique(
                FString::Format("No node holds the level of detail _LOD{}, though higher ones exist.", Lod));
        }
    }

    // A level's new number is how many levels below it are held
    for (FGltfRun& Run : Import.Runs)
    {
        int32 Present = 0;
        for (int32 Below = 0; Below < Run.Lod; ++Below)
        {
            Present += static_cast<int32>((Import.LodMask >> Below) & 1u);
        }
        Run.Lod = Present;
    }
}

TResult<void> FGltfReader::AddNode(FGltfImport& Import, const cgltf_node& Node, int32 Parent, int32 ParentLod,
    int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision)
{
    const int32 Index = Import.Mesh.Nodes.Num();
    const FString Name =
        Node.name != nullptr ? FString(Node.name) : FString::Format("Node {}", cgltf_node_index(Import.Data, &Node));

    // A node's own name gives its role; without one it keeps the role of the node above it
    const TOptional<EMeshCollisionShape> OwnCollision = GetCollisionShape(Name);
    const TOptional<EMeshCollisionShape> Collision = OwnCollision.IsSet() ? OwnCollision : ParentCollision;
    const int32 OwnLod = FMeshes::GetLod(Name);
    const int32 Lod = OwnLod > 0 ? OwnLod : ParentLod;
    FMatrix44 Local;
    cgltf_node_transform_local(&Node, &Local.M[0][0]);
    const bool bSocket = Node.mesh == nullptr && Node.children_count == 0 && !Collision.IsSet();
    FMeshNode MeshNode;
    MeshNode.Name = Name;
    MeshNode.Parent = Parent;
    MeshNode.Transform = ToEngineTransform(Import, Local);
    MeshNode.bSocket = bSocket;
    Import.Mesh.Nodes.Add(MeshNode);

    FMatrix44 World;
    cgltf_node_transform_world(&Node, &World.M[0][0]);
    const int32 Part = Collision.IsSet() ? ParentPart : GetPart(Import, Name, Index, ParentPart, World);
    WarnIfSheared(Import, World, Name);

    // A part's corners lie in its own space, so an entity that draws it places it
    const FMatrix44 Placed = Part >= 0 ? Import.PartInverses[Part] * World : World;
    if (Collision.IsSet())
    {
        // An empty node that only groups others gives no shape of its own
        if (Node.mesh != nullptr || Node.children_count == 0)
        {
            AddCollision(Import, Node, Collision.GetValue(), Index, Part, Name);
        }
    }
    else
    {
        if (Node.light != nullptr)
        {
            AddLight(Import, *Node.light, World, Lod, Name);
        }
        if (Node.mesh != nullptr)
        {
            Import.LodMask |= static_cast<uint8>(1u << Lod);
            WarnIfMirrored(Import, World, Name);
        }
        for (cgltf_size Primitive = 0; Node.mesh != nullptr && Primitive < Node.mesh->primitives_count; ++Primitive)
        {
            ENGINE_RETURN_IF_ERROR(AddPrimitive(Import, Node.mesh->primitives[Primitive], Placed, Lod, Part, Name));
        }
    }
    for (cgltf_size Child = 0; Child < Node.children_count; ++Child)
    {
        ENGINE_RETURN_IF_ERROR(AddNode(Import, *Node.children[Child], Index, Lod, Part, Collision));
    }
    return {};
}

int32 FGltfReader::GetPart(
    FGltfImport& Import, FStringView Name, int32 NodeIndex, int32 ParentPart, const FMatrix44& World)
{
    if (!Name.StartsWith(FMeshes::PartPrefix, ECaseSensitivity::Insensitive))
    {
        return ParentPart;
    }

    // A part is known by its name without the level of detail, so its simpler levels join it
    const int32 Found = FMeshes::FindPart(Import.Mesh, Name);
    if (Found >= 0)
    {
        return Found;
    }
    FMeshPart MeshPart;
    MeshPart.Node = NodeIndex;
    MeshPart.Parent = ParentPart;
    Import.Mesh.Parts.Add(MeshPart);
    Import.PartInverses.Add(World.GetAffineInverse());
    return Import.Mesh.Parts.Num() - 1;
}

void FGltfReader::WarnIfSheared(FGltfImport& Import, const FMatrix44& World, FStringView Name)
{
    for (int32 First = 0; First < 3; ++First)
    {
        const FVector A = World.GetColumn(First);
        const FVector B = World.GetColumn((First + 1) % 3);
        if (FMath::Abs(FVector::DotProduct(A, B)) > 1.0e-3f * A.Length() * B.Length())
        {
            Import.Mesh.Warnings.AddUnique(FString::Format(
                "The node '{}' is turned under a node with uneven scale, so its place as a node is only close.", Name));
            return;
        }
    }
}

void FGltfReader::WarnIfMirrored(FGltfImport& Import, const FMatrix44& World, FStringView Name)
{
    if (World.GetDeterminant3() < 0.0f)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format(
            "The node '{}' is mirrored; its triangles are turned around so they face the way their normals do.", Name));
    }
}

void FGltfReader::AddLight(
    FGltfImport& Import, const cgltf_light& Light, const FMatrix44& World, int32 Lod, FStringView Name)
{
    if (Light.type != cgltf_light_type_point && Light.type != cgltf_light_type_spot)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' holds a directional light, which is left out; a "
                                                       "scene's sun is a directional light component.",
            Name));
        return;
    }
    if (Lod > 0)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' holds a light under a level of detail, which is "
                                                       "left out; the full mesh's lights shine at every distance.",
            Name));
        return;
    }

    // A light shines along its node's -Z; a range of 0 means none was given
    const FVector Axis = ToEngine(-World.GetColumn(2), 1.0f);
    const float Length = Axis.Length();
    const bool bSpot = Light.type == cgltf_light_type_spot;
    const float Outer = bSpot ? FMath::RadiansToDegrees(Light.spot_outer_cone_angle) : 180.0f;
    FMeshLight MeshLight;
    MeshLight.Position = ToEngine(World.GetColumn(3), Import.UnitsPerMeter);
    MeshLight.Direction = Length > 1.0e-12f ? Axis / Length : FVector::Forward();
    MeshLight.Color = FLinearColor(Light.color[0], Light.color[1], Light.color[2], 1.0f);
    MeshLight.Intensity = FMath::Max(Light.intensity, 0.0f);
    MeshLight.Range = FMath::Max(Light.range, 0.0f) * Import.UnitsPerMeter;
    MeshLight.InnerConeAngle = bSpot ? FMath::Min(FMath::RadiansToDegrees(Light.spot_inner_cone_angle), Outer) : 0.0f;
    MeshLight.OuterConeAngle = Outer;
    Import.Mesh.Lights.Add(MeshLight);
}

void FGltfReader::AddCollision(FGltfImport& Import, const cgltf_node& Node, EMeshCollisionShape Shape, int32 NodeIndex,
    int32 Part, FStringView Name)
{
    FMeshCollision Collision;
    Collision.Shape = Shape;
    Collision.Node = NodeIndex;
    Collision.Part = Part;
    for (cgltf_size Primitive = 0; Node.mesh != nullptr && Primitive < Node.mesh->primitives_count; ++Primitive)
    {
        const cgltf_accessor* const Positions = FindAttributes(Node.mesh->primitives[Primitive]).Positions;
        for (cgltf_size Index = 0; Positions != nullptr && Index < Positions->count; ++Index)
        {
            float Position[3] = {};
            cgltf_accessor_read_float(Positions, Index, Position, 3);
            Collision.Points.Add(ToEngine(FVector(Position[0], Position[1], Position[2]), Import.UnitsPerMeter));
        }
    }

    // Corners that triangles share appear once
    Collision.Points.SortUnique([](const FVector& A, const FVector& B)
    {
        return A.X != B.X ? A.X < B.X : (A.Y != B.Y ? A.Y < B.Y : A.Z < B.Z);
    });
    if (Collision.Points.IsEmpty())
    {
        Import.Mesh.Warnings.AddUnique(
            FString::Format("The collision node '{}' has no triangles, so it gives no shape.", Name));
        return;
    }
    Import.Mesh.Collision.Add(MoveTemp(Collision));
}

TOptional<EMeshCollisionShape> FGltfReader::GetCollisionShape(FStringView Name)
{
    // The name prefix of each collision shape
    struct FCollisionPrefix final
    {
        /** The prefix, matched without regard to case */
        FStringView Prefix;

        /** The shape it gives */
        EMeshCollisionShape Shape = EMeshCollisionShape::Box;
    };
    static constexpr FCollisionPrefix Prefixes[] = {
        {"COL_Box_", EMeshCollisionShape::Box},
        {"COL_Sphere_", EMeshCollisionShape::Sphere},
        {"COL_Capsule_", EMeshCollisionShape::Capsule},
        {"COL_Hull_", EMeshCollisionShape::Hull},
    };
    for (const FCollisionPrefix& Entry : Prefixes)
    {
        if (Name.StartsWith(Entry.Prefix, ECaseSensitivity::Insensitive))
        {
            return Entry.Shape;
        }
    }
    return {};
}

FTransform FGltfReader::ToEngineTransform(const FGltfImport& Import, const FMatrix44& Matrix)
{
    // The engine's axes are glTF's turned and mirrored: its X, Y and Z are glTF's Z, -X and Y
    const FVector Columns[3] = {
        ToEngine(Matrix.GetColumn(2), 1.0f), ToEngine(-Matrix.GetColumn(0), 1.0f), ToEngine(Matrix.GetColumn(1), 1.0f)};
    FVector Scale = FVector(Columns[0].Length(), Columns[1].Length(), Columns[2].Length());
    if (FVector::DotProduct(Columns[0], FVector::CrossProduct(Columns[1], Columns[2])) < 0.0f)
    {
        Scale.X = -Scale.X;
    }
    FTransform Transform;
    Transform.Location = ToEngine(Matrix.GetColumn(3), Import.UnitsPerMeter);
    Transform.Scale = Scale;
    if (FMath::Abs(Scale.X) < 1.0e-12f || FMath::Abs(Scale.Y) < 1.0e-12f || FMath::Abs(Scale.Z) < 1.0e-12f)
    {
        return Transform;
    }
    Transform.Rotation = FQuat::FromAxes(Columns[0] / Scale.X, Columns[1] / Scale.Y, Columns[2] / Scale.Z);
    return Transform;
}

FVector FGltfReader::ToEngine(const FVector& Vector, float Scale)
{
    // glTF: +Z forward, -X right, +Y up
    return FVector(Vector.Z * Scale, -Vector.X * Scale, Vector.Y * Scale);
}
