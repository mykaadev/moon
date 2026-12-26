#include "World/Clips/Subsystems/SBoneAttachmentsSubsystem.h"

#include "Assets/Objects/MAssetLoader.h"
#include "World/Clips/Components/CBoneAttachmentComponent.h"
#include "World/Clips/Libraries/LBoneAttachmentsLibrary.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogClips = FLogCategory("World");

void SBoneAttachmentsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.bLast = true;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CBoneAttachmentComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SBoneAttachmentsSubsystem>(MoveTemp(Type));
}

void SBoneAttachmentsSubsystem::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void SBoneAttachmentsSubsystem::OnFixedUpdate(MWorld& World, [[maybe_unused]] float FixedDeltaTime)
{
    PlaceAll(World);
}

void SBoneAttachmentsSubsystem::OnEditUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    PlaceAll(World);
}

void SBoneAttachmentsSubsystem::PlaceAll(MWorld& World)
{
    ENGINE_TRACE_SCOPE("World.BoneAttachments");
    TArray<FEntity> Now;
    World.Each<CBoneAttachmentComponent, CTransformComponent>([this, &Now](FEntity Child, const CBoneAttachmentComponent& Attachment, const CTransformComponent&)
    {
        Now.Add(Child);
        Place(Child, Attachment.Bone);
    });
    for (const FEntity Old : Attached)
    {
        if (Old.IsValid() && !Old.HasComponent<CBoneAttachmentComponent>() && Old.HasComponent<CTransformComponent>())
        {
            Old.EditComponent<CTransformComponent>().bMounted = false;
        }
    }
    Attached = MoveTemp(Now);
}

void SBoneAttachmentsSubsystem::Place(FEntity Child, FStringView Bone)
{
    const FEntity Parent = Child.GetParent();
    if (Loader == nullptr || !Parent.IsValid())
    {
        return;
    }
    const TOptional<FTransform> Found = Bone.IsEmpty() ? TOptional<FTransform>() : LBoneAttachmentsLibrary::FindPlace(Parent, Bone, *Loader);
    const CStaticMeshComponent* const Mesh = Parent.FindComponent<CStaticMeshComponent>();
    if (!Found.IsSet() && !Bone.IsEmpty() && (Mesh == nullptr || Loader->FindMeshData(Mesh->Mesh).IsValid()))
    {
        const FString Key = FString::Format("{} {}", Child.GetName(), Bone);
        if (!Told.Contains(Key))
        {
            Told.Add(Key);
            LLogLibrary::Warning(LogClips, "'{}' cannot be attached to '{}': the mesh of its parent has no bone or socket of that name.", Child.GetName(), Bone);
        }
    }
    const CTransformComponent& Transform = Child.GetComponent<CTransformComponent>();
    const FTransform Mount = Found.Get(FTransform::Identity());
    if (Transform.bMounted != Found.IsSet() || (Found.IsSet() && Transform.Mount != Mount))
    {
        CTransformComponent& Edited = Child.EditComponent<CTransformComponent>();
        Edited.Mount = Mount;
        Edited.bMounted = Found.IsSet();
    }
}
