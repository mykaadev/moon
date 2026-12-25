#include "Clips/MClips.h"

#include "Assets/MAssetLoader.h"
#include "Clips/Components/ClipComponents.h"
#include "Clips/Library/FBoneAttachments.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Meshes/Library/FMeshPoses.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogClips = FLogCategory("World");

void MClips::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&FReflection::GetStruct<FClipComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MClips>(MoveTemp(Type));
}

void MClips::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
}

void MClips::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    const auto Play = [FixedDeltaTime](MEntity Entity, const FClipComponent& Player)
    {
        const float Moved = Player.bPlaying ? FixedDeltaTime * Player.Speed : 0.0f;
        if (Moved != 0.0f || Player.Moved != 0.0f)
        {
            FClipComponent& Edited = Entity.EditComponent<FClipComponent>();
            Edited.Time += Moved;
            Edited.Moved = Moved;
        }
    };
    World.Each<FClipComponent>(Play);
    MoveNodes(World);
}

void MClips::OnUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    ShowPoses(World, World.GetDrawnBlend());
}

void MClips::OnEditUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    MoveNodes(World);
    ShowPoses(World, 1.0f);
}

float MClips::GetTimeIn(float Length, float Seconds, bool bLoop)
{
    if (!bLoop || Length <= 0.0f)
    {
        return FMath::Clamp(Seconds, 0.0f, FMath::Max(Length, 0.0f));
    }
    return FMath::Clamp(Seconds - Length * FMath::Floor(Seconds / Length), 0.0f, Length);
}

void MClips::MoveNodes(MWorld& World)
{
    if (Loader == nullptr)
    {
        return;
    }
    const auto MoveOne = [this](MEntity Entity, const FClipComponent& Player, const FStaticMeshComponent& Mesh)
    {
        int32 Clip = IndexNone;
        const TSharedPtr<const FMeshData> Data = FBoneAttachments::HasAny(Entity) ? FindClip(Player, Mesh, Clip) : nullptr;
        if (Data.IsValid())
        {
            TArray<FTransform> Nodes = FMeshPoses::GetRestPose(*Data);
            FMeshPoses::Sample(Data->Clips[Clip], GetTimeIn(Data->Clips[Clip].Length, Player.Time, Player.bLoop), Nodes);
            Entity.FindOrAddComponent<FPoseComponent>().Nodes = MoveTemp(Nodes);
        }
    };
    World.Each<FClipComponent, FStaticMeshComponent>(MoveOne);
}

void MClips::ShowPoses(MWorld& World, float Blend)
{
    ENGINE_TRACE_SCOPE("World.Clips");
    if (Loader == nullptr)
    {
        return;
    }
    const auto Show = [this, Blend](MEntity Entity, const FClipComponent& Player, const FStaticMeshComponent& Mesh)
    {
        int32 Clip = IndexNone;
        const TSharedPtr<const FMeshData> Data = FindClip(Player, Mesh, Clip);
        if (!Data.IsValid())
        {
            return;
        }

        // Only another time or clip changes the pose, so what stands still costs nothing more
        const float Seconds = GetTimeIn(Data->Clips[Clip].Length, Player.Time - Player.Moved * (1.0f - Blend), Player.bLoop);
        const FPoseComponent* const Shown = Entity.FindComponent<FPoseComponent>();
        if (Shown != nullptr && Shown->Pose.IsValid() && Shown->Pose->Mesh == Data && Shown->Clip == Clip && Shown->Seconds == Seconds)
        {
            return;
        }
        TArray<FTransform> Nodes = FMeshPoses::GetRestPose(*Data);
        FMeshPoses::Sample(Data->Clips[Clip], Seconds, Nodes);
        FPoseComponent& Pose = Shown != nullptr ? Entity.EditComponent<FPoseComponent>() : Entity.AddComponent<FPoseComponent>();
        Pose.Pose = FMeshPoses::MakePose(Data, MoveTemp(Nodes));
        Pose.Clip = Clip;
        Pose.Seconds = Seconds;
    };
    World.Each<FClipComponent, FStaticMeshComponent>(Show);
    RemovePoses(World);
}

void MClips::RemovePoses(MWorld& World)
{
    TArray<MEntity> Done;
    World.Each<FPoseComponent>([this, &Done](MEntity Entity, const FPoseComponent& Pose)
    {
        if (Pose.Clip == IndexNone)
        {
            return;
        }
        const FClipComponent* const Player = Entity.FindComponent<FClipComponent>();
        const FStaticMeshComponent* const Mesh = Entity.FindComponent<FStaticMeshComponent>();
        int32 Clip = IndexNone;
        if (Player == nullptr || Mesh == nullptr || !FindClip(*Player, *Mesh, Clip).IsValid())
        {
            Done.Add(Entity);
        }
    });
    for (const MEntity Entity : Done)
    {
        Entity.RemoveComponent<FPoseComponent>();
    }
}

TSharedPtr<const FMeshData> MClips::FindClip(const FClipComponent& Player, const FStaticMeshComponent& Mesh, int32& OutClip)
{
    OutClip = IndexNone;
    if (!Mesh.Mesh.IsValid())
    {
        return nullptr;
    }
    const TSharedPtr<const FMeshData> Data = Loader->FindMeshData(Mesh.Mesh);
    if (!Data.IsValid())
    {
        Loader->RequestMeshData(Mesh.Mesh);
        return nullptr;
    }
    OutClip = Player.Clip.IsEmpty() ? (Data->Clips.IsEmpty() ? IndexNone : 0) : FMeshPoses::FindClip(*Data, Player.Clip);
    if (OutClip != IndexNone)
    {
        return Data;
    }
    const FString Key = FString::Format("{} {}", Mesh.Mesh, Player.Clip);
    if (!Told.Contains(Key))
    {
        Told.Add(Key);
        FLog::Warning(LogClips, "The mesh {} has no clip '{}', so it stays at rest.", Mesh.Mesh, Player.Clip);
    }
    return nullptr;
}
