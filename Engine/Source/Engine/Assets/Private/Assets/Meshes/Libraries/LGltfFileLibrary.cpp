#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"

#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FGltfImport.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"

#include <cgltf.h>

TResult<FMeshData> LGltfFileLibrary::Load(FStringView FilePath, float Scale)
{
    ENGINE_TRACE_SCOPE("Gltf.Load");
    MGltfData Data;
    ENGINE_RETURN_IF_ERROR(Data.Open(FilePath));
    FGltfImport Import;
    Import.Data = &Data.Get();
    Import.UnitsPerMeter = FGltfImport::CentimetersPerMeter * Scale;
    LGltfReaderLibrary::AddMaterials(Import);
    if (TResult<void> Added = LGltfReaderLibrary::AddSkins(Import); Added.IsError())
    {
        return MakeError("The glTF model '{}': {}", FilePath, Added.GetError().Message);
    }
    const cgltf_scene* const Scene = Data.Get().scene != nullptr
        ? Data.Get().scene
        : (Data.Get().scenes_count > 0 ? &Data.Get().scenes[0] : nullptr);
    for (cgltf_size Index = 0; Scene != nullptr && Index < Scene->nodes_count; ++Index)
    {
        if (TResult<void> Added = LGltfReaderLibrary::AddNode(Import, *Scene->nodes[Index], -1, -1, {}); Added.IsError())
        {
            return MakeError("The glTF model '{}': {}", FilePath, Added.GetError().Message);
        }
    }

    LGltfReaderLibrary::AddSections(Import);
    LGltfReaderLibrary::FinishBones(Import);
    LGltfReaderLibrary::AddClips(Import);
    if (Import.bTangents)
    {
        LGltfReaderLibrary::MakeTangents(Import);
    }
    LMeshesLibrary::Finish(Import.Mesh);
    if (LMeshesLibrary::GetFullTriangles(Import.Mesh).IsEmpty() && Import.Mesh.Parts.IsEmpty() && Import.Mesh.Clips.IsEmpty())
    {
        return MakeError("The glTF model '{}' has no triangles.", FilePath);
    }
    return MoveTemp(Import.Mesh);
}

TResult<TArray<FImage>> LGltfFileLibrary::LoadImages(
    FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings)
{
    ENGINE_TRACE_SCOPE("Gltf.LoadImages");
    MGltfData File;
    ENGINE_RETURN_IF_ERROR(File.Open(FilePath));
    const cgltf_data& Data = File.Get();
    const FString Directory = LPathLibrary::GetDirectory(FilePath);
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
        TResult<FImage> Decoded = LGltfReaderLibrary::ReadImage(Data.images[FileImage], Directory);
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
        if (const TResult<void> Made = LImagesLibrary::MakeMips(Images[Index], MeshImages[Index].Cutoff); Made.IsError())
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
    TResult<TArray<uint8>> Read = LAssetFileLibrary::ReadBytes(FilePath);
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

TResult<void> LGltfReaderLibrary::AddNode(FGltfImport& Import, const cgltf_node& Node, int32 Parent,
    int32 ParentPart, TOptional<EMeshCollisionShape> ParentCollision)
{
    const FString Name =
        Node.name != nullptr ? FString(Node.name) : FString::Format("Node {}", cgltf_node_index(Import.Data, &Node));
    if (IsSimplerCopy(Name))
    {
        Import.Mesh.Warnings.AddUnique("The nodes whose names end in _LOD1 to _LOD9 are left out, with all below them: "
                                       "the engine makes the simpler copies for far away itself.");
        return {};
    }
    const int32 Index = Import.Mesh.Nodes.Num();

    // A node's own name gives its role; without one it keeps the role of the node above it
    const TOptional<EMeshCollisionShape> OwnCollision = GetCollisionShape(Name);
    const TOptional<EMeshCollisionShape> Collision = OwnCollision.IsSet() ? OwnCollision : ParentCollision;
    FMatrix44 Local;
    cgltf_node_transform_local(&Node, &Local.M[0][0]);

    // The tip of a bone is no place to attach things to
    const int32 FileNode = static_cast<int32>(cgltf_node_index(Import.Data, &Node));
    const bool bSocket = Node.mesh == nullptr && Node.children_count == 0 && !Collision.IsSet() && Import.Joints[FileNode] == 0;
    Import.NodePlaces[FileNode] = Index;
    FMeshNode MeshNode;
    MeshNode.Name = Name;
    MeshNode.Parent = Parent;
    MeshNode.Transform = Import.Animated[FileNode] != 0 && !Node.has_matrix ? ToEngineParts(Import, Node) : ToEngineTransform(Import, Local);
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
            AddLight(Import, *Node.light, World, Name);
        }

        // Bones place the corners of a skin, and the node that holds it does not count
        FGltfPlace Place;
        Place.Skin = Node.skin != nullptr ? &Import.Skins[static_cast<int32>(cgltf_skin_index(Import.Data, Node.skin))] : nullptr;
        Place.World = Place.Skin != nullptr ? Place.Skin->Shape : Placed;
        Place.Part = Place.Skin != nullptr ? -1 : Part;
        Place.Node = Index;
        if (Place.Skin != nullptr && Part >= 0)
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' follows bones, so it is not in the part above it.", Name));
        }
        if (Node.mesh != nullptr)
        {
            WarnIfMirrored(Import, Place.Skin != nullptr ? Place.World : World, Name);
        }
        for (cgltf_size Primitive = 0; Node.mesh != nullptr && Primitive < Node.mesh->primitives_count; ++Primitive)
        {
            ENGINE_RETURN_IF_ERROR(AddPrimitive(Import, Node.mesh->primitives[Primitive], Place, Name));
        }
    }
    for (cgltf_size Child = 0; Child < Node.children_count; ++Child)
    {
        ENGINE_RETURN_IF_ERROR(AddNode(Import, *Node.children[Child], Index, Part, Collision));
    }
    return {};
}

int32 LGltfReaderLibrary::GetPart(
    FGltfImport& Import, FStringView Name, int32 NodeIndex, int32 ParentPart, const FMatrix44& World)
{
    if (!Name.StartsWith(LMeshesLibrary::PartPrefix, ECaseSensitivity::Insensitive))
    {
        return ParentPart;
    }

    // Nodes of one name are one part
    const int32 Found = LMeshesLibrary::FindPart(Import.Mesh, Name);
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

void LGltfReaderLibrary::WarnIfSheared(FGltfImport& Import, const FMatrix44& World, FStringView Name)
{
    for (int32 First = 0; First < 3; ++First)
    {
        const FVector A = World.GetColumn(First);
        const FVector B = World.GetColumn((First + 1) % 3);
        if (LMathLibrary::Abs(FVector::DotProduct(A, B)) > 1.0e-3f * A.Length() * B.Length())
        {
            Import.Mesh.Warnings.AddUnique(FString::Format(
                "The node '{}' is turned under a node with uneven scale, so its place as a node is only close.", Name));
            return;
        }
    }
}

void LGltfReaderLibrary::WarnIfMirrored(FGltfImport& Import, const FMatrix44& World, FStringView Name)
{
    if (World.GetDeterminant3() < 0.0f)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format(
            "The node '{}' is mirrored; its triangles are turned around so they face the way their normals do.", Name));
    }
}

void LGltfReaderLibrary::AddLight(
    FGltfImport& Import, const cgltf_light& Light, const FMatrix44& World, FStringView Name)
{
    if (Light.type != cgltf_light_type_point && Light.type != cgltf_light_type_spot)
    {
        Import.Mesh.Warnings.AddUnique(FString::Format("The node '{}' holds a directional light, which is left out; a "
                                                       "scene's sun is a directional light component.",
            Name));
        return;
    }
    // A light shines along its node's -Z; a range of 0 means none was given
    const FVector Axis = ToEngine(-World.GetColumn(2), 1.0f);
    const float Length = Axis.Length();
    const bool bSpot = Light.type == cgltf_light_type_spot;
    const float Outer = bSpot ? LMathLibrary::RadiansToDegrees(Light.spot_outer_cone_angle) : 180.0f;
    FMeshLight MeshLight;
    MeshLight.Position = ToEngine(World.GetColumn(3), Import.UnitsPerMeter);
    MeshLight.Direction = Length > 1.0e-12f ? Axis / Length : FVector::Forward();
    MeshLight.Color = FLinearColor(Light.color[0], Light.color[1], Light.color[2], 1.0f);
    MeshLight.Intensity = LMathLibrary::Max(Light.intensity, 0.0f);
    MeshLight.Range = LMathLibrary::Max(Light.range, 0.0f) * Import.UnitsPerMeter;
    MeshLight.InnerConeAngle = bSpot ? LMathLibrary::Min(LMathLibrary::RadiansToDegrees(Light.spot_inner_cone_angle), Outer) : 0.0f;
    MeshLight.OuterConeAngle = Outer;
    Import.Mesh.Lights.Add(MeshLight);
}

void LGltfReaderLibrary::AddCollision(FGltfImport& Import, const cgltf_node& Node, EMeshCollisionShape Shape, int32 NodeIndex,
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

bool LGltfReaderLibrary::IsSimplerCopy(FStringView Name)
{
    // _LOD1 to _LOD9: five characters at the end
    static constexpr int32 EndingLength = 5;
    const char Digit = Name.Len() >= EndingLength ? Name[Name.Len() - 1] : '\0';
    return Digit >= '1' && Digit <= '9'
        && Name.Mid(Name.Len() - EndingLength, 4).Equals("_LOD", ECaseSensitivity::Insensitive);
}

TOptional<EMeshCollisionShape> LGltfReaderLibrary::GetCollisionShape(FStringView Name)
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

FTransform LGltfReaderLibrary::ToEngineTransform(const FGltfImport& Import, const FMatrix44& Matrix)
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
    if (LMathLibrary::Abs(Scale.X) < 1.0e-12f || LMathLibrary::Abs(Scale.Y) < 1.0e-12f || LMathLibrary::Abs(Scale.Z) < 1.0e-12f)
    {
        return Transform;
    }
    Transform.Rotation = FQuat::FromAxes(Columns[0] / Scale.X, Columns[1] / Scale.Y, Columns[2] / Scale.Z);
    return Transform;
}

FTransform LGltfReaderLibrary::ToEngineParts(const FGltfImport& Import, const cgltf_node& Node)
{
    FTransform Transform;
    if (Node.has_translation)
    {
        Transform.Location = ToEngine(FVector(Node.translation[0], Node.translation[1], Node.translation[2]), Import.UnitsPerMeter);
    }
    if (Node.has_rotation)
    {
        Transform.Rotation = ToEngineRotation(Node.rotation[0], Node.rotation[1], Node.rotation[2], Node.rotation[3]);
    }
    if (Node.has_scale)
    {
        Transform.Scale = FVector(Node.scale[2], Node.scale[0], Node.scale[1]);
    }
    return Transform;
}

FVector LGltfReaderLibrary::ToEngine(const FVector& Vector, float Scale)
{
    // glTF: +Z forward, -X right, +Y up
    return FVector(Vector.Z * Scale, -Vector.X * Scale, Vector.Y * Scale);
}
