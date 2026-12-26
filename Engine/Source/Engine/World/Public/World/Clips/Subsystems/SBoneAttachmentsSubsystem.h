#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"

// Moves what is attached to the bones of a mesh along with them, after everything that moves bones ran
class SBoneAttachmentsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which worlds make with their first Attach to Bone */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's asset loader, which reads the meshes; without one, nothing is attached */
    void Initialize(class MSession& Session) override;

    /** Puts everything attached to where its bone is after this step */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** The same in a world that does not play */
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    /** Makes the transform of Child relative to the bone or socket Bone of its parent, or to its parent when that has no such bone */
    void Place(FEntity Child, FStringView Bone);

private: // Functions
    /** Places everything attached, and lets go of what is attached no more */
    void PlaceAll(MWorld& World);

private: // Variables
    /** Where the meshes are read; null when the session has none */
    class MAssetLoader* Loader = nullptr;

    /** What is attached now */
    TArray<FEntity> Attached;

    /** The bones and entities that were told not to fit, each once */
    TSet<FString> Told;
};
