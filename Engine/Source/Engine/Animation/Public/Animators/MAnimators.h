#pragma once

#include "Animators/Data/FAnimatorTold.h"
#include "Animators/Data/FNotifyCall.h"
#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// Moves the Animators of a world on in each fixed step, and shows them on their meshes and sprites
class MAnimators final : public MSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which worlds make with their first Animator */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's animation sets */
    void Initialize(class MSession& InSession) override;

    /** Shows the first pictures, before anything is drawn */
    void OnStart(class MWorld& World) override;

    /** Moves each Animator on, shows it, then runs what happened on the way */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** The same for the Animators that ignore the time scale, with the real time of the frame */
    void OnUpdate(MWorld& World, float DeltaTime) override;

    /** Shows characters with a model in the first pose that they take */
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    /** Changes Sprite to the picture of Sequence for Layer at Share of its round, from the skins of Animator or from Set. Gives the picture, or null when the layer has none */
    static const struct FSequencePicture* ShowLayer(const struct FAnimatorComponent& Animator, const struct FAnimationSet& Set, const struct FAnimationSequence& Sequence,
        FStringView Layer, int32 Direction, float Share, class MAnimationSets& Sets, struct FSpriteComponent& Sprite);

private: // Types
    /** Which Animators move on */
    enum class EWhich : uint8
    {
        All,
        InGameTime,
        InRealTime,
    };

private: // Functions
    /** Moves Which Animators on by DeltaTime and tells what happened */
    void Move(MWorld& World, EWhich Which, float DeltaTime);

    /** Moves the Animator of Entity on by DeltaTime and shows it */
    void Step(MEntity Entity, const FAnimatorComponent& Animator, float DeltaTime);

    /** Moves the sequence that Animator names on by DeltaTime. The set that it plays, or null for nothing to show */
    const FAnimationSet* StepSequence(MEntity Entity, const FAnimatorComponent& Animator, struct FAnimatorStateComponent& State, float DeltaTime);

    /** Moves the graph of Animator on by DeltaTime. The set that it plays, or null for nothing to show */
    const FAnimationSet* StepGraph(MEntity Entity, const FAnimatorComponent& Animator, FAnimatorStateComponent& State, float DeltaTime);

    /** The mesh of Entity that Set moves, once it is read; null for a set of pictures */
    [[nodiscard]] TSharedPtr<const struct FMeshData> FindMesh(MEntity Entity, const FAnimationSet& Set) const;

    /** Notes the recipe Steps, whose pose is at Place, for the mesh of Entity */
    static void TakePose(MEntity Entity, const TSharedPtr<const FMeshData>& Mesh, const TArray<struct FPoseStep>& Steps, int32 Place);

    /** Works out the poses that are due */
    void WorkPoses(MWorld& World);

    /** Shows each mesh between its last two poses, and lets go of those that no Animator moves any more */
    void ShowPoses(MWorld& World);

    /** Runs the waiting calls and events */
    void Tell(MWorld& World, float DeltaTime);

    /** Changes the sprite of Entity, when it has one, to its picture. A part is drawn as one with the sprite of its parent */
    const FSequencePicture* Show(MEntity Entity, const FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence, FStringView Layer,
        int32 Direction, float Share, bool bPart) const;

private: // Variables
    /** Where the sets are read from; null when the session has none */
    MAnimationSets* Sets = nullptr;

    /** Knows the real time of a frame, and has the files */
    MSession* Session = nullptr;

    /** Works out poses; null when the session has none, and one after the other then */
    class MJobSystem* Jobs = nullptr;

    /** What the notifies of this step do, kept to reuse its memory */
    TArray<FNotifyCall> Calls;

    /** What the Animators tell in this step, kept to reuse its memory */
    TArray<FAnimatorTold> Told;
};
