#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"

int32 LMeshPosesLibrary::FindClip(const FMeshData& Data, FStringView Name)
{
    return Data.Clips.IndexOfByPredicate([Name](const FMeshClip& Clip)
    {
        return Clip.Name.Equals(Name, ECaseSensitivity::Insensitive);
    });
}

TArray<FTransform> LMeshPosesLibrary::GetRestPose(const FMeshData& Data)
{
    TArray<FTransform> Pose;
    Pose.Reserve(Data.Nodes.Num());
    for (const FMeshNode& Node : Data.Nodes)
    {
        Pose.Add(Node.Transform);
    }
    return Pose;
}

void LMeshPosesLibrary::Sample(const FMeshClip& Clip, float Seconds, TArray<FTransform>& Pose)
{
    for (const FMeshTrack& Track : Clip.Tracks)
    {
        if (!Pose.IsValidIndex(Track.Node))
        {
            continue;
        }
        FTransform& Place = Pose[Track.Node];
        float Alpha = 0.0f;
        if (const int32 Key = FindKey(Track.LocationTimes, Seconds, Alpha); Key != IndexNone)
        {
            Place.Location = Alpha > 0.0f ? Track.Locations[Key] + (Track.Locations[Key + 1] - Track.Locations[Key]) * Alpha : Track.Locations[Key];
        }
        if (const int32 Key = FindKey(Track.RotationTimes, Seconds, Alpha); Key != IndexNone)
        {
            Place.Rotation = Alpha > 0.0f ? FQuat::Slerp(Track.Rotations[Key], Track.Rotations[Key + 1], Alpha) : Track.Rotations[Key];
        }
        if (const int32 Key = FindKey(Track.ScaleTimes, Seconds, Alpha); Key != IndexNone)
        {
            Place.Scale = Alpha > 0.0f ? Track.Scales[Key] + (Track.Scales[Key + 1] - Track.Scales[Key]) * Alpha : Track.Scales[Key];
        }
    }
}

TSharedPtr<const FMeshPose> LMeshPosesLibrary::MakePose(const TSharedPtr<const FMeshData>& Mesh, TArray<FTransform> Nodes)
{
    TSharedPtr<FMeshPose> Pose = MakeShared<FMeshPose>();
    Pose->Mesh = Mesh;
    Pose->Nodes = MoveTemp(Nodes);
    Pose->Places = GetNodeMatrices(*Mesh, Pose->Nodes);
    Pose->Bones = GetBoneMatrices(*Mesh, Pose->Places);

    // The corners that no bone moves stay within the box of the mesh at rest
    Pose->BoundsMin = Mesh->BoundsMin;
    Pose->BoundsMax = Mesh->BoundsMax;
    FVector Min;
    FVector Max;
    if (GetBounds(*Mesh, Pose->Places, Min, Max))
    {
        Pose->BoundsMin = FVector::Min(Pose->BoundsMin, Min);
        Pose->BoundsMax = FVector::Max(Pose->BoundsMax, Max);
    }
    return Pose;
}

TArray<FMatrix44> LMeshPosesLibrary::GetNodeMatrices(const FMeshData& Data, TArrayView<const FTransform> Pose)
{
    // Parents come before their children. Matrices keep the shear that a turn under an uneven scale makes
    TArray<FMatrix44> Matrices;
    Matrices.Reserve(Data.Nodes.Num());
    for (int32 Index = 0; Index < Data.Nodes.Num(); ++Index)
    {
        const FMatrix44 Local = FMatrix44::FromTransform(Pose.IsValidIndex(Index) ? Pose[Index] : Data.Nodes[Index].Transform);
        const int32 Parent = Data.Nodes[Index].Parent;
        Matrices.Add(Matrices.IsValidIndex(Parent) ? Matrices[Parent] * Local : Local);
    }
    return Matrices;
}

FTransform LMeshPosesLibrary::GetNodePlace(const FMeshData& Data, TArrayView<const FTransform> Pose, int32 Node)
{
    FTransform Place;
    for (int32 Current = Node; Data.Nodes.IsValidIndex(Current); Current = Data.Nodes[Current].Parent)
    {
        Place = Place * (Pose.IsValidIndex(Current) ? Pose[Current] : Data.Nodes[Current].Transform);
    }
    return Place;
}

TArray<FMatrix44> LMeshPosesLibrary::GetBoneMatrices(const FMeshData& Data, TArrayView<const FMatrix44> Nodes)
{
    TArray<FMatrix44> Matrices;
    Matrices.Reserve(Data.Bones.Num());
    for (const FMeshBone& Bone : Data.Bones)
    {
        Matrices.Add(Nodes.IsValidIndex(Bone.Node) ? Nodes[Bone.Node] * Bone.InverseBind : FMatrix44::Identity());
    }
    return Matrices;
}

FVector LMeshPosesLibrary::GetPosition(const FMeshData& Data, int32 Vertex, TArrayView<const FMatrix44> Bones)
{
    const FVector& Bound = Data.Vertices[Vertex].Position;
    FVector Moved;
    uint32 Sum = 0;
    for (int32 Index = 0; Data.Weights.IsValidIndex(Vertex) && Index < FMeshWeights::MaxBones; ++Index)
    {
        const FMeshWeights& Weights = Data.Weights[Vertex];
        if (Weights.Weights[Index] != 0)
        {
            Moved = Moved + Bones[Weights.Bones[Index]].TransformPoint(Bound) * (static_cast<float>(Weights.Weights[Index]) / static_cast<float>(FMeshWeights::Whole));
            Sum += Weights.Weights[Index];
        }
    }
    return Sum != 0 ? Moved : Bound;
}

bool LMeshPosesLibrary::GetBounds(const FMeshData& Data, TArrayView<const FMatrix44> Nodes, FVector& OutMin, FVector& OutMax)
{
    // A corner lies between where each of its bones would take it, and so within the box around the boxes of all bones
    bool bFound = false;
    for (const FMeshBone& Bone : Data.Bones)
    {
        const FMatrix44 Place = Nodes.IsValidIndex(Bone.Node) ? Nodes[Bone.Node] : FMatrix44::Identity();
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            const FVector Point = Place.TransformPoint(FVector((Corner & 1) != 0 ? Bone.BoundsMax.X : Bone.BoundsMin.X,
                (Corner & 2) != 0 ? Bone.BoundsMax.Y : Bone.BoundsMin.Y, (Corner & 4) != 0 ? Bone.BoundsMax.Z : Bone.BoundsMin.Z));
            OutMin = bFound ? FVector::Min(OutMin, Point) : Point;
            OutMax = bFound ? FVector::Max(OutMax, Point) : Point;
            bFound = true;
        }
    }
    return bFound;
}

int32 LMeshPosesLibrary::FindKey(TArrayView<const float> Times, float Seconds, float& OutAlpha)
{
    OutAlpha = 0.0f;
    if (Times.IsEmpty())
    {
        return IndexNone;
    }

    // The last key that is not after Seconds
    int32 First = 0;
    int32 Count = Times.Num();
    while (Count > 1)
    {
        const int32 Half = Count / 2;
        First = Times[First + Half] <= Seconds ? First + Half : First;
        Count -= Half;
    }
    if (First + 1 < Times.Num() && Seconds > Times[First])
    {
        OutAlpha = (Seconds - Times[First]) / (Times[First + 1] - Times[First]);
    }
    return First;
}
