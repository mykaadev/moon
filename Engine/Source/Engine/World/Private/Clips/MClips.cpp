#include "Clips/MClips.h"

#include "Assets/MAssetLoader.h"
#include "Clips/Components/ClipComponents.h"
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

void MClips::OnUpdate(MWorld& World, float DeltaTime)
{
    const auto Play = [DeltaTime](MEntity Entity, const FClipComponent& Player)
    {
        if (Player.bPlaying)
        {
            Entity.EditComponent<FClipComponent>().Time += DeltaTime * Player.Speed;
        }
    };
    World.Each<FClipComponent>(Play);
    ShowPoses(World);
}

void MClips::OnEditUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    ShowPoses(World);
}

float MClips::GetTimeIn(float Length, float Seconds, bool bLoop)
{
    if (!bLoop || Length <= 0.0f)
    {
        return FMath::Clamp(Seconds, 0.0f, FMath::Max(Length, 0.0f));
    }
    return FMath::Clamp(Seconds - Length * FMath::Floor(Seconds / Length), 0.0f, Length);
}

void MClips::ShowPoses(MWorld& World)
{
    ENGINE_TRACE_SCOPE("World.Clips");
    if (Loader == nullptr)
    {
        return;
    }
    const auto Show = [this](MEntity Entity, const FClipComponent& Player, const FStaticMeshComponent& Mesh)
    {
        int32 Clip = IndexNone;
        const TSharedPtr<const FMeshData> Data = FindClip(Player, Mesh, Clip);
        if (!Data.IsValid())
        {
            return;
        }

        // Only another time or clip changes the pose, so what stands still costs nothing more
        const float Seconds = GetTimeIn(Data->Clips[Clip].Length, Player.Time, Player.bLoop);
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
