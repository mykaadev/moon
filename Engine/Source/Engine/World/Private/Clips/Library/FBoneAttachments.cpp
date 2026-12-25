#include "Clips/Library/FBoneAttachments.h"

#include "Assets/MAssetLoader.h"
#include "Clips/Components/ClipComponents.h"
#include "Clips/MBoneAttachments.h"
#include "Components/Data/Components.h"
#include "Meshes/Library/FMeshes.h"
#include "Meshes/Library/FMeshPoses.h"
#include "World/MWorld.h"

bool FBoneAttachments::HasAny(MEntity Entity)
{
    return Entity.GetChildren().ContainsByPredicate([](const MEntity& Child) { return Child.HasComponent<FBoneAttachmentComponent>(); });
}

TOptional<FTransform> FBoneAttachments::FindPlace(MEntity Entity, FStringView Bone, MAssetLoader& Loader)
{
    const FStaticMeshComponent* const Mesh = Entity.FindComponent<FStaticMeshComponent>();
    if (Mesh == nullptr || !Mesh->Mesh.IsValid())
    {
        return {};
    }
    const TSharedPtr<const FMeshData> Data = Loader.FindMeshData(Mesh->Mesh);
    if (!Data.IsValid())
    {
        Loader.RequestMeshData(Mesh->Mesh);
        return {};
    }
    const int32 Node = FMeshes::FindNode(*Data, Bone);
    if (Node == IndexNone)
    {
        return {};
    }
    const FPoseComponent* const Pose = Entity.FindComponent<FPoseComponent>();
    const bool bMoves = Pose != nullptr && Pose->Nodes.Num() == Data->Nodes.Num();
    return bMoves ? FMeshPoses::GetNodePlace(*Data, Pose->Nodes, Node) : FMeshes::GetNodeTransform(*Data, Node);
}

bool FBoneAttachments::Attach(MEntity Child, FStringView Bone)
{
    if (!Child.GetParent().IsValid())
    {
        return false;
    }
    Child.FindOrAddComponent<FBoneAttachmentComponent>().Bone = FString(Bone);
    FTransform& Local = Child.FindOrAddComponent<FTransformComponent>().Local;
    Local.Location = FVector();
    Local.Rotation = FQuat::Identity();
    MBoneAttachments* const Attachments = Child.GetWorld()->FindSubsystem<MBoneAttachments>();
    if (Attachments != nullptr)
    {
        Attachments->Place(Child, Bone);
    }
    return true;
}
