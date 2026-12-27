#include "Assets/Libraries/LCookedFileLibrary.h"

#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Core/Binary/Libraries/LBinaryLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Templates/Types/TypeHash.h"


// What each file holds, as its first eight bytes: "MOONMESH" and "MOONIMGS" read as a number
static constexpr uint64 MeshTag = 0x4853454D4E4F4F4Dull;
static constexpr uint64 ImagesTag = 0x53474D494E4F4F4Dull;

// The bytes before a file's data: what it holds, its key and the hash of the rest
static constexpr int32 HeaderSize = 3 * static_cast<int32>(sizeof(uint64));

uint64 LCookedFileLibrary::GetKey(TArrayView<const uint8> Source, TArrayView<const uint8> Meta)
{
    uint64 Key = LHashLibrary::Bytes(0, Source);
    Key = HashCombine(Key, LHashLibrary::Bytes(0, Meta));
    Key = HashCombine(Key, GetLayoutHash());
    Key = HashCombine(Key, Bc7Level);
    return HashCombine(Key, ImportVersion);
}

TResult<uint64> LCookedFileLibrary::ReadKey(FStringView SourcePath, TArray<uint8>* OutSource)
{
    // The model and its scale make the files. What else the head of an asset says, such as how soft a plant is, needs no new ones
    TResult<TArray<uint8>> Source = LFileSystemLibrary::ReadBinaryFile(SourcePath);
    ENGINE_RETURN_IF_ERROR(Source);
    const TArray<uint8>& Bytes = Source.GetValue();
    const FStringView Whole = FStringView(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
    const FStringView Data = LAssetFileLibrary::IsAssetPath(SourcePath) ? LAssetFileLibrary::GetData(Whole) : Whole;
    const float Scale = LAssetFileLibrary::LoadMetaOf(SourcePath).MeshImport.Scale;
    const uint64 Key = GetKey(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Data.GetData()), Data.Len()),
        TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Scale), static_cast<int32>(sizeof(Scale))));
    if (OutSource != nullptr)
    {
        *OutSource = Source.StealValue();
    }
    return Key;
}

bool LCookedFileLibrary::CanCook(FStringView SourcePath)
{
    return LAssetFileLibrary::IsAssetPath(SourcePath) || SourcePath.EndsWith(".glb", ECaseSensitivity::Insensitive);
}

FString LCookedFileLibrary::GetDirectory(FStringView ContentDirectory)
{
    if (const FString Shared = LSystemLibrary::GetEnvironmentValue("MOON_COOKED_DATA"); !Shared.IsEmpty())
    {
        return LPathLibrary::Normalize(Shared);
    }
    return LPathLibrary::Combine(LPathLibrary::GetDirectory(LPathLibrary::Normalize(ContentDirectory)), "Intermediate/Cooked");
}

FString LCookedFileLibrary::GetPath(FStringView Directory, uint64 Key, FStringView Extension)
{
    return LPathLibrary::Combine(Directory, FString::Format("{:02x}/{:016x}.{}", Key >> 56, Key, Extension));
}

uint64 LCookedFileLibrary::GetLayoutHash()
{
    static constexpr uint64 Hash =
        HashCombine(LBinaryLibrary::HashLayout<FMeshData>(), LBinaryLibrary::HashLayout<TArray<FImage>>());
    return Hash;
}

TArray<uint8> LCookedFileLibrary::WriteMesh(const FMeshData& Data, uint64 Key)
{
    TArray<uint8> Bytes;
    WriteHeader(Bytes, MeshTag, Key);
    LBinaryLibrary::Write(Bytes, Data);
    SealHeader(Bytes);
    return Bytes;
}

TResult<FMeshData> LCookedFileLibrary::ReadMesh(TArrayView<const uint8> Bytes, uint64 Key)
{
    ENGINE_RETURN_IF_ERROR(CheckHeader(Bytes, MeshTag, Key, "mesh"));
    LBinaryLibrary::FReader Reader = LBinaryLibrary::FReader(Bytes, HeaderSize);
    FMeshData Data;
    if (!LBinaryLibrary::Read(Reader, Data) || Reader.GetLeft() != 0 || !IsWhole(Data))
    {
        return MakeError("The cooked mesh is cut short or damaged.");
    }
    return Data;
}

TArray<uint8> LCookedFileLibrary::WriteImages(const TArray<FImage>& Images, const TArray<FString>& Warnings, uint64 Key)
{
    TArray<uint8> Bytes;
    WriteHeader(Bytes, ImagesTag, Key);
    LBinaryLibrary::Write(Bytes, Images);
    LBinaryLibrary::Write(Bytes, Warnings);
    SealHeader(Bytes);
    return Bytes;
}

TResult<TArray<FImage>> LCookedFileLibrary::ReadImages(TArrayView<const uint8> Bytes, uint64 Key, TArray<FString>& OutWarnings)
{
    ENGINE_RETURN_IF_ERROR(CheckHeader(Bytes, ImagesTag, Key, "images"));
    LBinaryLibrary::FReader Reader = LBinaryLibrary::FReader(Bytes, HeaderSize);
    TArray<FImage> Images;
    TArray<FString> Warnings;
    if (!LBinaryLibrary::Read(Reader, Images) || !LBinaryLibrary::Read(Reader, Warnings) || Reader.GetLeft() != 0
        || !IsWhole(Images))
    {
        return MakeError("The cooked images are cut short or damaged.");
    }
    OutWarnings.Append(MoveTemp(Warnings));
    return Images;
}

void LCookedFileLibrary::WriteHeader(TArray<uint8>& Bytes, uint64 Tag, uint64 Key)
{
    LBinaryLibrary::Write(Bytes, Tag);
    LBinaryLibrary::Write(Bytes, Key);
    LBinaryLibrary::Write(Bytes, uint64{0});
}

void LCookedFileLibrary::SealHeader(TArray<uint8>& Bytes)
{
    const uint64 Sum = LHashLibrary::Bytes(0, TArrayView<const uint8>(Bytes.GetData() + HeaderSize, Bytes.Num() - HeaderSize));
    LMemoryLibrary::Copy(Bytes.GetData() + HeaderSize - sizeof(Sum), &Sum, sizeof(Sum));
}

TResult<void> LCookedFileLibrary::CheckHeader(TArrayView<const uint8> Bytes, uint64 Tag, uint64 Key, FStringView Type)
{
    LBinaryLibrary::FReader Reader = LBinaryLibrary::FReader(Bytes);
    uint64 FileTag = 0;
    uint64 FileKey = 0;
    uint64 FileSum = 0;
    if (!LBinaryLibrary::Read(Reader, FileTag) || FileTag != Tag)
    {
        return MakeError("The file holds no cooked {}.", Type);
    }
    if (!LBinaryLibrary::Read(Reader, FileKey) || FileKey != Key)
    {
        return MakeError("The cooked {} were made from another asset file or engine version.", Type);
    }

    // A file of the right length can still hold a changed byte; the sum over the rest finds it
    if (!LBinaryLibrary::Read(Reader, FileSum) || FileSum != LHashLibrary::Bytes(0, Reader.GetRest()))
    {
        return MakeError("The cooked {} are damaged.", Type);
    }
    return {};
}

bool LCookedFileLibrary::AreClustersWhole(const FMeshData& Data)
{
    // The clusters of the full mesh fill each section that has any, one after the other
    TArray<uint32> Filled;
    Filled.SetNum(Data.Sections.Num(), 0);
    const int32 GroupCount = Data.ClusterGroups.Num();
    for (const FMeshCluster& Cluster : Data.Clusters)
    {
        const uint64 First = static_cast<uint64>(static_cast<uint32>(Cluster.FirstTriangle)) * 3;
        const uint64 Count = static_cast<uint64>(static_cast<uint32>(Cluster.TriangleCount)) * 3;
        if (!Data.Sections.IsValidIndex(Cluster.Section) || Cluster.FirstTriangle < 0 || Cluster.TriangleCount < 1
            || First + Count > static_cast<uint64>(Data.Indices.Num()) || Cluster.Group < -1
            || Cluster.Group >= GroupCount || Cluster.Parent < -1 || Cluster.Parent >= GroupCount
            || (Cluster.Level == 0) != (Cluster.Group == -1))
        {
            return false;
        }
        if ((Cluster.Group != -1 && Data.ClusterGroups[Cluster.Group].Section != Cluster.Section)
            || (Cluster.Parent != -1 && Data.ClusterGroups[Cluster.Parent].Section != Cluster.Section))
        {
            return false;
        }
        if (Cluster.Level == 0)
        {
            uint32& Place = Filled[Cluster.Section];
            if (First != static_cast<uint64>(Data.Sections[Cluster.Section].FirstIndex) + Place)
            {
                return false;
            }
            Place += static_cast<uint32>(Count);
        }
    }
    for (int32 Index = 0; Index < Data.Sections.Num(); ++Index)
    {
        if (Filled[Index] != 0 && Filled[Index] != Data.Sections[Index].IndexCount)
        {
            return false;
        }
    }
    return !Data.ClusterGroups.ContainsByPredicate([&Data](const FMeshClusterGroup& Group)
    {
        return !Data.Sections.IsValidIndex(Group.Section) || Group.FirstCluster < 0 || Group.ClusterCount < 1
            || Group.ClusterCount > Data.Clusters.Num() - Group.FirstCluster;
    });
}

bool LCookedFileLibrary::AreBonesWhole(const FMeshData& Data)
{
    if (!Data.Weights.IsEmpty() && Data.Weights.Num() != Data.Vertices.Num())
    {
        return false;
    }
    for (const FMeshWeights& Weights : Data.Weights)
    {
        for (int32 Index = 0; Index < FMeshWeights::MaxBones; ++Index)
        {
            if (Weights.Weights[Index] != 0 && !Data.Bones.IsValidIndex(Weights.Bones[Index]))
            {
                return false;
            }
        }
    }
    const bool bBonesFit = !Data.Bones.ContainsByPredicate([&Data](const FMeshBone& Bone) { return Bone.Node < -1 || Bone.Node >= Data.Nodes.Num(); });
    return bBonesFit && !Data.Clips.ContainsByPredicate([&Data](const FMeshClip& Clip)
    {
        return Clip.Tracks.ContainsByPredicate([&Data](const FMeshTrack& Track)
        {
            return !Data.Nodes.IsValidIndex(Track.Node) || Track.LocationTimes.Num() != Track.Locations.Num() || Track.RotationTimes.Num() != Track.Rotations.Num()
                || Track.ScaleTimes.Num() != Track.Scales.Num();
        });
    });
}

bool LCookedFileLibrary::IsWhole(const FMeshData& Data)
{
    const uint32 VertexCount = static_cast<uint32>(Data.Vertices.Num());
    for (const uint32 Index : Data.Indices)
    {
        if (Index >= VertexCount)
        {
            return false;
        }
    }
    for (const FMeshSection& Section : Data.Sections)
    {
        if (static_cast<uint64>(Section.FirstIndex) + Section.IndexCount > static_cast<uint64>(Data.Indices.Num())
            || Section.Part < -1 || Section.Part >= Data.Parts.Num())
        {
            return false;
        }
    }
    if (!AreClustersWhole(Data) || !AreBonesWhole(Data))
    {
        return false;
    }
    for (const FMeshNode& Node : Data.Nodes)
    {
        if (Node.Parent < -1 || Node.Parent >= Data.Nodes.Num())
        {
            return false;
        }
    }
    for (const FMeshPart& Part : Data.Parts)
    {
        if (!Data.Nodes.IsValidIndex(Part.Node) || Part.Parent < -1 || Part.Parent >= Data.Parts.Num())
        {
            return false;
        }
    }
    for (const FMeshCollision& Shape : Data.Collision)
    {
        if (Shape.Node < -1 || Shape.Node >= Data.Nodes.Num() || Shape.Part < -1 || Shape.Part >= Data.Parts.Num())
        {
            return false;
        }
    }
    const int32 TriangleCount = Data.Indices.Num() / 3;
    for (const int32 Triangle : Data.BvhTriangles)
    {
        if (Triangle < 0 || Triangle >= TriangleCount)
        {
            return false;
        }
    }
    for (const FMeshBvhNode& Node : Data.BvhNodes)
    {
        const bool bLeaf = Node.Count > 0;
        const int64 Last = static_cast<int64>(Node.FirstOrChild) + (bLeaf ? Node.Count : 2);
        if (Node.Count < 0 || Node.FirstOrChild < 0 || Last > (bLeaf ? Data.BvhTriangles.Num() : Data.BvhNodes.Num()))
        {
            return false;
        }
    }
    return true;
}

bool LCookedFileLibrary::IsWhole(const TArray<FImage>& Images)
{
    for (const FImage& Image : Images)
    {
        if (Image.Width < 0 || Image.Height < 0
            || (Image.Width > 0
                && (Image.MipCount < 1
                    || Image.Pixels.Num()
                        != LImagesLibrary::GetByteCount(Image.Width, Image.Height, Image.MipCount, Image.Format))))
        {
            return false;
        }
    }
    return true;
}
