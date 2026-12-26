#pragma once

#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Types/FAnimatorMove.h"
#include "Animation/Poses/Types/FPoseEye.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Moves the Animators of a world on in each fixed step, and shows them on their meshes and sprites
class SAnimatorsSubsystem final : public SSubsystem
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

    /** Notes where View looks from, as those far away need fewer poses */
    void AddToView(MWorld& World, struct FSceneView& View) override;

    /** Moves the noted places along with World */
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;

    /** Changes Sprite to the picture of Sequence for Layer at Share of its round, from the skins of Animator or from Set. Gives the picture, or null when the layer has none */
    static const struct FSequencePicture* ShowLayer(const struct CAnimatorComponent& Animator, const struct FAnimationSet& Set, const struct FAnimationSequence& Sequence,
        FStringView Layer, int32 Direction, float Share, class SAnimationSetsSubsystem& Sets, struct CSpriteComponent& Sprite);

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

    /** Finds Which Animators move on, with all that they need for a step of DeltaTime */
    void FindMoving(MWorld& World, EWhich Which, float DeltaTime);

    /** Finds what Move needs; false when it plays nothing yet */
    [[nodiscard]] bool Prepare(struct FAnimatorMove& Move, float DeltaTime) const;

    /** Moves Move on by DeltaTime and works out its pose. Workers run it for several at once */
    void Step(FAnimatorMove& Move, float DeltaTime) const;

    /** Moves the sequence that the Animator of Move names on by DeltaTime */
    void StepSequence(FAnimatorMove& Move, float DeltaTime) const;

    /** Moves the graph of Move on by DeltaTime */
    void StepGraph(FAnimatorMove& Move, float DeltaTime) const;

    /** Takes the recipe Steps, whose pose is at Place, as the pose that Move comes to in this step */
    static void TakePose(FAnimatorMove& Move, const TArray<struct FPoseStep>& Steps, int32 Place);

    /** Works out the pose that is due for Pose */
    static void WorkPose(struct CAnimatorPoseComponent& Pose);

    /** Shows the pictures of Move on its sprite and on those of its layers */
    void ShowPictures(const FAnimatorMove& Move) const;

    /** Runs Work for each of Count, on several threads when there are */
    void RunEach(int32 Count, const TFunction<void(int32)>& Work) const;

    /** Shows each mesh between its last two poses, and lets go of those that no Animator moves any more */
    void ShowPoses(MWorld& World);

    /** Runs the waiting calls and events */
    void Tell(MWorld& World, float DeltaTime);

    /** Changes the sprite of Entity, when it has one, to its picture. A part is drawn as one with the sprite of its parent */
    const FSequencePicture* Show(FEntity Entity, const CAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence, FStringView Layer,
        int32 Direction, float Share, bool bPart) const;

private: // Variables
    /** Where the sets are read from; null when the session has none */
    SAnimationSetsSubsystem* Sets = nullptr;

    /** Knows the real time of a frame, and has the files */
    MSession* Session = nullptr;

    /** Works out poses; null when the session has none, and one after the other then */
    class MJobSystem* Jobs = nullptr;

    /** The Animators that move in this step, kept to reuse its memory */
    TArray<FAnimatorMove> Moving;

    /** How many fixed steps there were */
    uint32 StepCount = 0;

    /** Where the views of the last frame look from; none before the first frame */
    TArray<FPoseEye> Eyes;

    /** The same while the views of this frame are added */
    TArray<FPoseEye> NextEyes;

    /** What the notifies of this step do, kept to reuse its memory */
    TArray<FNotifyCall> Calls;

    /** What the Animators tell in this step, kept to reuse its memory */
    TArray<FAnimatorTold> Told;
};
