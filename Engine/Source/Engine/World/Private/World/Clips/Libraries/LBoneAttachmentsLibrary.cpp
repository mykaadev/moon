#include "World/Clips/Libraries/LBoneAttachmentsLibrary.h"

#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "World/Clips/Components/CBoneAttachmentComponent.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Clips/Subsystems/SBoneAttachmentsSubsystem.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

bool LBoneAttachmentsLibrary::HasAny(FEntity Entity)
{
    return Entity.GetChildren().ContainsByPredicate([](const FEntity& Child) { return Child.HasComponent<CBoneAttachmentComponent>(); });
}

TOptional<FTransform> LBoneAttachmentsLibrary::FindPlace(FEntity Entity, FStringView Bone, MAssetLoader& Loader)
{
    const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>();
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
    const int32 Node = LMeshesLibrary::FindNode(*Data, Bone);
    if (Node == IndexNone)
    {
        return {};
    }
    const CPoseComponent* const Pose = Entity.FindComponent<CPoseComponent>();
    const bool bMoves = Pose != nullptr && Pose->Nodes.Num() == Data->Nodes.Num();
    return bMoves ? LMeshPosesLibrary::GetNodePlace(*Data, Pose->Nodes, Node) : LMeshesLibrary::GetNodeTransform(*Data, Node);
}

bool LBoneAttachmentsLibrary::Attach(FEntity Child, FStringView Bone)
{
    if (!Child.GetParent().IsValid())
    {
        return false;
    }
    Child.FindOrAddComponent<CBoneAttachmentComponent>().Bone = FString(Bone);
    FTransform& Local = Child.FindOrAddComponent<CTransformComponent>().Local;
    Local.Location = FVector();
    Local.Rotation = FQuat::Identity();
    SBoneAttachmentsSubsystem* const Attachments = Child.GetWorld()->FindSubsystem<SBoneAttachmentsSubsystem>();
    if (Attachments != nullptr)
    {
        Attachments->Place(Child, Bone);
    }
    return true;
}
