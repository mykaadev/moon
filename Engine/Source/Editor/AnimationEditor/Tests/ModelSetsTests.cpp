#include "Animation/AnimationSets/Types/FAnimationSet.h"
#include "AnimationEditor/Models/Libraries/LModelSetsLibrary.h"

#include <doctest/doctest.h>

// A model with the clips Walk, which ends as it begins, and Fall, which does not
static FMeshData MakeModel()
{
    FMeshData Mesh;
    FMeshClip& Walk = Mesh.Clips.Emplace();
    Walk.Name = "Walk";
    FMeshTrack& Steps = Walk.Tracks.Emplace();
    Steps.LocationTimes = {0, 1, 2};
    Steps.Locations = {FVector(0, 0, 0), FVector(30, 0, 0), FVector(0, 0, 0)};
    FMeshClip& Fall = Mesh.Clips.Emplace();
    Fall.Name = "Fall";
    FMeshTrack& Drop = Fall.Tracks.Emplace();
    Drop.LocationTimes = {0, 1};
    Drop.Locations = {FVector(0, 0, 90), FVector(0, 0, 0)};
    return Mesh;
}

TEST_CASE("ModelSets: each clip becomes a sequence, and only one that ends as it begins goes round")
{
    const FMeshData Mesh = MakeModel();
    const FAssetId Model = FAssetId::New();
    FAnimationSet Set;
    Set.Model = Model;
    CHECK(LModelSetsLibrary::AddClips(Set, FAnimationSet(Set), Mesh, Model) == 2);
    REQUIRE(Set.Sequences.Num() == 2);
    CHECK(Set.Sequences[0].Name == "Walk");
    CHECK(Set.Sequences[0].Clip == "Walk");
    CHECK_FALSE(Set.Sequences[0].Model.IsValid());
    CHECK(Set.Sequences[0].bLoop);
    CHECK_FALSE(Set.Sequences[1].bLoop);
    CHECK(LModelSetsLibrary::FindFreeClips(Set, Mesh, Model).IsEmpty());
    CHECK(LModelSetsLibrary::AddClips(Set, FAnimationSet(Set), Mesh, Model) == 0);
}

TEST_CASE("ModelSets: the clips of another model keep that model, and a name that is taken gets a number")
{
    const FMeshData Mesh = MakeModel();
    const FAssetId Other = FAssetId::New();
    FAnimationSet Set;
    Set.Model = FAssetId::New();
    FAnimationSequence& Own = Set.Sequences.Emplace();
    Own.Name = "Walk";
    Own.Clip = "Walk";
    CHECK(LModelSetsLibrary::AddClips(Set, FAnimationSet(Set), Mesh, Other) == 2);
    REQUIRE(Set.Sequences.Num() == 3);
    CHECK(Set.Sequences[1].Name == "Walk 2");
    CHECK(Set.Sequences[1].Model == Other);
}
