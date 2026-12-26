#pragma once

#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Subsystems/SSubsystem.h"

// The project's animation sets, each with all that it takes from its base, kept until a file changes
class SAnimationSetsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers it with Types as a subsystem of the session, run before each frame draws */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's files and flipbooks */
    void Initialize(class MSession& Session) override;

    /** Forgets the sets when a file changed, so they are read again */
    void OnFrame(float DeltaTime) override;

    /** The set Id, with all that it takes from its base; null when it cannot be read. It stays until the frame ends */
    [[nodiscard]] const FAnimationSet* FindSet(FAssetId Id);

    /** The flipbook Id, or null when it cannot be read */
    [[nodiscard]] const FFlipbook* FindFlipbook(FAssetId Id) { return Id.IsValid() ? Flipbooks->FindFlipbook(Id) : nullptr; }

    /** The model Id once it is read, or null; asks for it when nobody did */
    [[nodiscard]] TSharedPtr<const FMeshData> FindModel(FAssetId Id);

    /** False while a model that Set plays clips of is read. A set of pictures is always ready */
    [[nodiscard]] bool IsReady(const FAnimationSet& Set);

    /** Makes all that Set, which FindSet gave, needs to move Mesh, or to show its pictures when that is null. FindClip, FindFlipbook and GetLength then only read until the frame ends,
        so several threads can call them for Set at once. False while a model that it plays clips of is read */
    [[nodiscard]] bool Prepare(const FAnimationSet& Set, const TSharedPtr<const FMeshData>& Mesh);

    /** The clip that Sequence of Set plays, for the nodes of Mesh. Null when there is none, or while it is read. It stays until the frame ends */
    [[nodiscard]] TSharedPtr<const struct FSequenceClip> FindClip(const FAnimationSet& Set, const FAnimationSequence& Sequence, const TSharedPtr<const FMeshData>& Mesh);

    /** How long a round of Sequence of Set takes, in seconds: as long as its clip, or its first flipbook. 0 when it has none */
    [[nodiscard]] float GetLength(const FAnimationSet& Set, const FAnimationSequence& Sequence);

    /** A number that grows each time the sets are forgotten */
    [[nodiscard]] uint64 GetForgetCount() const { return ForgetCount; }

private: // Types
    /** A clip that was made ready for a mesh */
    struct FMadeClip final
    {
        /** The clip as its model has it, with the model, and the mesh that it is ready for */
        const FMeshClip* Source = nullptr;
        TSharedPtr<const FMeshData> Model;
        TSharedPtr<const FMeshData> Mesh;

        /** The clip */
        TSharedPtr<const FSequenceClip> Clip;
    };

    /** The clips of a set for one mesh, in the order of its sequences */
    struct FReadyClips final
    {
        /** The mesh */
        TSharedPtr<const FMeshData> Mesh;

        /** The clips; null for a sequence without one */
        TArray<TSharedPtr<const FSequenceClip>> Clips;
    };

    /** What Prepare made */
    struct FReadySet final
    {
        /** The set */
        const FAnimationSet* Set = nullptr;

        /** How long a round of each sequence takes, in seconds */
        TArray<float> Lengths;

        /** Its clips, for each mesh that plays them */
        TArray<FReadyClips> Meshes;
    };

private: // Functions
    /** The clip that Sequence of Set plays among those of its model, in OutModel; null when there is none */
    [[nodiscard]] const FMeshClip* FindSource(const FAnimationSet& Set, const FAnimationSequence& Sequence, TSharedPtr<const FMeshData>& OutModel);

    /** What Prepare made for Set, or null */
    [[nodiscard]] const FReadySet* FindReady(const FAnimationSet& Set) const;

    /** Finds the clip that Sequence of Set plays, and makes it ready for Mesh when nobody did yet */
    [[nodiscard]] TSharedPtr<const FSequenceClip> MakeClip(const FAnimationSet& Set, const FAnimationSequence& Sequence, const TSharedPtr<const FMeshData>& Mesh);

    /** The place of Sequence among those of Set; IndexNone for one from elsewhere */
    [[nodiscard]] static int32 GetPlace(const FAnimationSet& Set, const FAnimationSequence& Sequence);

    /** Forgets the clips, and what was made ready with them */
    void ForgetClips();

    /** The set Id with its bases; Below holds the sets that it is a base of. Null when it cannot be read */
    [[nodiscard]] TUniquePtr<FAnimationSet> Read(FAssetId Id, TArray<FAssetId>& Below);

private: // Variables
    /** Finds the files that changed */
    const class MAssetRegistry* Assets = nullptr;

    /** Reads the files */
    class SDataLibrarySubsystem* Files = nullptr;

    /** Reads the flipbooks */
    SFlipbookLibrarySubsystem* Flipbooks = nullptr;

    /** Reads the models; null when the session has none */
    class MAssetLoader* Loader = nullptr;

    /** The clips that were made ready, and how many times a model was read by then */
    TArray<FMadeClip> Clips;
    uint32 ModelReads = 0;

    /** The sets that are ready */
    TArray<FReadySet> Ready;

    /** The sets that were read, by asset; null for one that cannot be read */
    TMap<FAssetId, TUniquePtr<FAnimationSet>> Sets;

    /** How many times the sets were forgotten */
    uint64 ForgetCount = 0;
};
