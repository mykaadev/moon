#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"

// Plays the clips of a world: each entity with a Clip and a mesh gets the pose that is due
class SClipsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which worlds make with their first Clip */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset loader, which reads the clips; without one, nothing moves */
    void Initialize(class MSession& Session) override;

    /** Moves each clip on by FixedDeltaTime */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Sets the poses that this frame shows, between the last two steps */
    void OnUpdate(MWorld& World, float DeltaTime) override;

    /** Sets the poses at the times that the clips have, which stand still */
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    /** The time in a clip of Length seconds after Seconds of play, from its start again and again when bLoop */
    [[nodiscard]] static float GetTimeIn(float Length, float Seconds, bool bLoop);

private: // Types
    /** A pose that this frame shows */
    struct FDue final
    {
        /** Whose pose it is */
        FEntity Entity;

        /** Its mesh, and which of the clips it plays */
        TSharedPtr<const struct FMeshData> Data;
        int32 Clip = IndexNone;

        /** The time in the clip */
        float Seconds = 0.0f;

        /** The pose, once it is made */
        TSharedPtr<const struct FMeshPose> Pose;
    };

private: // Functions
    /** Gives each entity with a clip the pose that is Blend of the way from the last step but one to the last */
    void ShowPoses(MWorld& World, float Blend);

    /** Tells what is attached to the bones of each entity with a clip where they are after the last step */
    void MoveNodes(MWorld& World);

    /** Takes the poses of clips off the entities that play none now */
    void RemovePoses(MWorld& World);

    /** The mesh of Mesh with the clip that Player plays among its clips in OutClip; null when there is none, or not yet */
    [[nodiscard]] TSharedPtr<const struct FMeshData> FindClip(
        const struct CClipComponent& Player, const struct CStaticMeshComponent& Mesh, int32& OutClip);

private: // Variables
    /** Where the meshes are read; null when the session has none */
    class MAssetLoader* Loader = nullptr;

    /** The workers that make poses, or null to make them on this thread */
    class MJobSystem* Jobs = nullptr;

    /** The meshes and names of clips that were told not to be there, each once */
    TSet<FString> Told;
};
