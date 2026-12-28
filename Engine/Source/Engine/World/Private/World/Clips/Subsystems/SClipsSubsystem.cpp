#include "World/Clips/Subsystems/SClipsSubsystem.h"

#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "World/Clips/Components/CClipComponent.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Clips/Libraries/LBoneAttachmentsLibrary.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogClips = FLogCategory("World");

// The fewest poses that are worth another thread
static constexpr int32 PosesPerJob = 8;

void SClipsSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CClipComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SClipsSubsystem>(MoveTemp(Type));
}

void SClipsSubsystem::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

void SClipsSubsystem::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    const auto Play = [FixedDeltaTime](FEntity Entity, const CClipComponent& Player)
    {
        const float Moved = Player.bPlaying ? FixedDeltaTime * Player.Speed : 0.0f;
        if (Moved != 0.0f || Player.Moved != 0.0f)
        {
            CClipComponent& Edited = Entity.EditComponent<CClipComponent>();
            Edited.Time += Moved;
            Edited.Moved = Moved;
        }
    };
    World.Each<CClipComponent>(Play);
    MoveNodes(World);
}

void SClipsSubsystem::OnUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    ShowPoses(World, World.GetDrawnBlend());
}

void SClipsSubsystem::OnEditUpdate(MWorld& World, [[maybe_unused]] float DeltaTime)
{
    MoveNodes(World);
    ShowPoses(World, 1.0f);
}

float SClipsSubsystem::GetTimeIn(float Length, float Seconds, bool bLoop)
{
    if (!bLoop || Length <= 0.0f)
    {
        return LMathLibrary::Clamp(Seconds, 0.0f, LMathLibrary::Max(Length, 0.0f));
    }
    return LMathLibrary::Clamp(Seconds - Length * LMathLibrary::Floor(Seconds / Length), 0.0f, Length);
}

void SClipsSubsystem::MoveNodes(MWorld& World)
{
    if (Loader == nullptr)
    {
        return;
    }
    const auto MoveOne = [this](FEntity Entity, const CClipComponent& Player, const CStaticMeshComponent& Mesh)
    {
        int32 Clip = IndexNone;
        const TSharedPtr<const FMeshData> Data = LBoneAttachmentsLibrary::HasAny(Entity) ? FindClip(Player, Mesh, Clip) : nullptr;
        if (Data.IsValid())
        {
            TArray<FTransform> Nodes = LMeshPosesLibrary::GetRestPose(*Data);
            LMeshPosesLibrary::Sample(Data->Clips[Clip], GetTimeIn(Data->Clips[Clip].Length, Player.Time, Player.bLoop), Nodes);
            Entity.FindOrAddComponent<CPoseComponent>().Nodes = MoveTemp(Nodes);
        }
    };
    World.Each<CClipComponent, CStaticMeshComponent>(MoveOne);
}

void SClipsSubsystem::ShowPoses(MWorld& World, float Blend)
{
    ENGINE_TRACE_SCOPE("World.Clips");
    if (Loader == nullptr)
    {
        return;
    }
    TArray<FDue> Due;
    const auto Find = [this, Blend, &Due](FEntity Entity, const CClipComponent& Player, const CStaticMeshComponent& Mesh)
    {
        int32 Clip = IndexNone;
        const TSharedPtr<const FMeshData> Data = FindClip(Player, Mesh, Clip);
        if (!Data.IsValid())
        {
            return;
        }

        // Only another time or clip changes the pose, so what stands still costs nothing more
        const float Seconds = GetTimeIn(Data->Clips[Clip].Length, Player.Time - Player.Moved * (1.0f - Blend), Player.bLoop);
        const CPoseComponent* const Shown = Entity.FindComponent<CPoseComponent>();
        if (Shown != nullptr && Shown->Pose.IsValid() && Shown->Pose->Mesh == Data && Shown->Clip == Clip && Shown->Seconds == Seconds)
        {
            return;
        }
        FDue& Found = Due.Emplace();
        Found.Entity = Entity;
        Found.Data = Data;
        Found.Clip = Clip;
        Found.Seconds = Seconds;
    };
    World.Each<CClipComponent, CStaticMeshComponent>(Find);

    // A pose needs nothing of the others, so a crowd is posed on all threads
    const auto Make = [&Due](int32 Index)
    {
        FDue& Each = Due[Index];
        TArray<FTransform> Nodes = LMeshPosesLibrary::GetRestPose(*Each.Data);
        LMeshPosesLibrary::Sample(Each.Data->Clips[Each.Clip], Each.Seconds, Nodes);
        Each.Pose = LMeshPosesLibrary::MakePose(Each.Data, MoveTemp(Nodes));
    };
    MJobSystem::RunEach(Jobs, Due.Num(), PosesPerJob, Make);
    for (const FDue& Each : Due)
    {
        CPoseComponent& Pose = Each.Entity.FindOrAddComponent<CPoseComponent>();
        Pose.Pose = Each.Pose;
        Pose.Clip = Each.Clip;
        Pose.Seconds = Each.Seconds;
    }
    RemovePoses(World);
}

void SClipsSubsystem::RemovePoses(MWorld& World)
{
    TArray<FEntity> Done;
    World.Each<CPoseComponent>([this, &Done](FEntity Entity, const CPoseComponent& Pose)
    {
        if (Pose.Clip == IndexNone)
        {
            return;
        }
        const CClipComponent* const Player = Entity.FindComponent<CClipComponent>();
        const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>();
        int32 Clip = IndexNone;
        if (Player == nullptr || Mesh == nullptr || !FindClip(*Player, *Mesh, Clip).IsValid())
        {
            Done.Add(Entity);
        }
    });
    for (const FEntity Entity : Done)
    {
        Entity.RemoveComponent<CPoseComponent>();
    }
}

TSharedPtr<const FMeshData> SClipsSubsystem::FindClip(const CClipComponent& Player, const CStaticMeshComponent& Mesh, int32& OutClip)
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
    OutClip = Player.Clip.IsEmpty() ? (Data->Clips.IsEmpty() ? IndexNone : 0) : LMeshPosesLibrary::FindClip(*Data, Player.Clip);
    if (OutClip != IndexNone)
    {
        return Data;
    }
    const FString Key = FString::Format("{} {}", Mesh.Mesh, Player.Clip);
    if (!Told.Contains(Key))
    {
        Told.Add(Key);
        LLogLibrary::Warning(LogClips, "The mesh {} has no clip '{}', so it stays at rest.", Mesh.Mesh, Player.Clip);
    }
    return nullptr;
}
