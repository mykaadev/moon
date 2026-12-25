#include "Clips/MBoneAttachments.h"

#include "Assets/MAssetLoader.h"
#include "Clips/Components/ClipComponents.h"
#include "Clips/Library/FBoneAttachments.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogClips = FLogCategory("World");

void MBoneAttachments::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.bLast = true;
    Type.UsedWith = {&FReflection::GetStruct<FBoneAttachmentComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MBoneAttachments>(MoveTemp(Type));
}

void MBoneAttachments::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void MBoneAttachments::OnFixedUpdate(MWorld& World, [[maybe_unused]] float FixedDeltaTime)
{
    PlaceAll(World);
}

void MBoneAttachments::OnEditUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    PlaceAll(World);
}

void MBoneAttachments::PlaceAll(MWorld& World)
{
    ENGINE_TRACE_SCOPE("World.BoneAttachments");
    TArray<MEntity> Now;
    World.Each<FBoneAttachmentComponent, FTransformComponent>([this, &Now](MEntity Child, const FBoneAttachmentComponent& Attachment, const FTransformComponent&)
    {
        Now.Add(Child);
        Place(Child, Attachment.Bone);
    });
    for (const MEntity Old : Attached)
    {
        if (Old.IsValid() && !Old.HasComponent<FBoneAttachmentComponent>() && Old.HasComponent<FTransformComponent>())
        {
            Old.EditComponent<FTransformComponent>().bMounted = false;
        }
    }
    Attached = MoveTemp(Now);
}

void MBoneAttachments::Place(MEntity Child, FStringView Bone)
{
    const MEntity Parent = Child.GetParent();
    if (Loader == nullptr || !Parent.IsValid())
    {
        return;
    }
    const TOptional<FTransform> Found = Bone.IsEmpty() ? TOptional<FTransform>() : FBoneAttachments::FindPlace(Parent, Bone, *Loader);
    const FStaticMeshComponent* const Mesh = Parent.FindComponent<FStaticMeshComponent>();
    if (!Found.IsSet() && !Bone.IsEmpty() && (Mesh == nullptr || Loader->FindMeshData(Mesh->Mesh).IsValid()))
    {
        const FString Key = FString::Format("{} {}", Child.GetName(), Bone);
        if (!Told.Contains(Key))
        {
            Told.Add(Key);
            FLog::Warning(LogClips, "'{}' cannot be attached to '{}': the mesh of its parent has no bone or socket of that name.", Child.GetName(), Bone);
        }
    }
    const FTransformComponent& Transform = Child.GetComponent<FTransformComponent>();
    const FTransform Mount = Found.Get(FTransform::Identity());
    if (Transform.bMounted != Found.IsSet() || (Found.IsSet() && Transform.Mount != Mount))
    {
        FTransformComponent& Edited = Child.EditComponent<FTransformComponent>();
        Edited.Mount = Mount;
        Edited.bMounted = Found.IsSet();
    }
}
