#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "AssetsTestHelpers.h"

// Models with bones and clips that the tests share
class LMeshBonesTestLibrary final
{
public: // Functions
    LMeshBonesTestLibrary() = delete;

    /**
     * An arm of bones along glTF's up: Lower at the origin, Upper 1 m above it, and at its end the bone End and the empty node Hand. Three
     * corners at 0, 1 and 2 m follow Lower, both by half, and Upper. Bend turns Upper by a quarter about glTF's Z in one second. MeshNode is
     * where the node that holds the mesh is
     */
    [[nodiscard]] static FString SaveArm(const MTemporaryDirectory& Directory, FStringView MeshNode = "")
    {
        MGltfTestModel Model;
        const int32 Positions = Model.AddFloats({0, 0, 0, 0, 1, 0, 0, 2, 0}, 3);
        const int32 Joints = Model.AddJoints({0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
        const int32 Weights = Model.AddFloats({1, 0, 0, 0, 0.5f, 0.5f, 0, 0, 1, 0, 0, 0}, 4);
        const int32 Binds = Model.AddMatrices({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -1, 0, 1,
                1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -2, 0, 1});
        const int32 Times = Model.AddFloats({0.5f, 1, 1.5f}, 1);
        const int32 Turns = Model.AddFloats({0, 0, 0, 1, 0, 0, 0.3826834f, 0.9238795f, 0, 0, 0.7071068f, 0.7071068f}, 4);
        const int32 Places = Model.AddFloats({0, 0, 0, 0, 0, 1, 0, 0, 3}, 3);
        return Model.Save(Directory.GetPath(), "Arm",
            FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 3]}}], "nodes": [
            {{"name": "Lower", "children": [1]}}, {{"name": "Upper", "translation": [0, 1, 0], "children": [2, 4]}},
            {{"name": "Hand", "translation": [0, 1, 0]}}, {{"name": "Skin", "mesh": 0, "skin": 0{}}}, {{"name": "End", "translation": [0, 1, 0]}}],
            "skins": [{{"joints": [0, 1, 4], "inverseBindMatrices": {}}}],
            "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}, "JOINTS_0": {}, "WEIGHTS_0": {}}}}}]}}],
            "animations": [{{"name": "Bend", "samplers": [{{"input": {}, "output": {}}}, {{"input": {}, "output": {}, "interpolation": "STEP"}}],
            "channels": [{{"sampler": 0, "target": {{"node": 1, "path": "rotation"}}}},
            {{"sampler": 1, "target": {{"node": 0, "path": "translation"}}}}]}}])",
                MeshNode, Binds, Positions, Joints, Weights, Times, Turns, Times, Places));
    }

    /** Where the corners of Data are Seconds into its clip Clip */
    [[nodiscard]] static TArray<FVector> Pose(const FMeshData& Data, int32 Clip, float Seconds)
    {
        TArray<FTransform> Pose = LMeshPosesLibrary::GetRestPose(Data);
        LMeshPosesLibrary::Sample(Data.Clips[Clip], Seconds, Pose);
        const TArray<FMatrix44> Nodes = LMeshPosesLibrary::GetNodeMatrices(Data, Pose);
        const TArray<FMatrix44> Bones = LMeshPosesLibrary::GetBoneMatrices(Data, Nodes);
        TArray<FVector> Corners;
        for (int32 Vertex = 0; Vertex < Data.Vertices.Num(); ++Vertex)
        {
            Corners.Add(LMeshPosesLibrary::GetPosition(Data, Vertex, Bones));
        }
        return Corners;
    }
};

TEST_CASE("Bones and a clip come in with a model, and move its corners to where the file says")
{
    const MTemporaryDirectory Directory;
    const FMeshData Mesh = LMeshImportTestLibrary::Load(LMeshBonesTestLibrary::SaveArm(Directory));

    // A bone that moves no corner is only a node
    REQUIRE(Mesh.Nodes.Num() == 5);
    REQUIRE(Mesh.Bones.Num() == 2);
    REQUIRE(Mesh.Weights.Num() == 3);
    REQUIRE(Mesh.Clips.Num() == 1);
    CHECK(Mesh.Clips[0].Name == "Bend");
    CHECK(Mesh.Clips[0].Length == doctest::Approx(1.0f));
    CHECK(LMeshPosesLibrary::FindClip(Mesh, "bend") == 0);
    CHECK(LMeshPosesLibrary::FindClip(Mesh, "Walk") == -1);

    // An empty node at the end of a bone is a socket, and another bone is not. The shares of a corner add up exactly
    CHECK(Mesh.Nodes[LMeshesLibrary::FindNode(Mesh, "Hand")].bSocket);
    CHECK_FALSE(Mesh.Nodes[LMeshesLibrary::FindNode(Mesh, "End")].bSocket);
    CHECK(static_cast<uint32>(Mesh.Weights[1].Weights[0]) + Mesh.Weights[1].Weights[1] == FMeshWeights::Whole);
    CHECK(Mesh.Vertices[2].Position.Equals(FVector(0.0f, 0.0f, 200.0f), 0.01f));

    // At first the corners are where they were bound
    const TArray<FVector> First = LMeshBonesTestLibrary::Pose(Mesh, 0, 0.0f);
    CHECK(First[0].Equals(FVector(0.0f, 0.0f, 0.0f), 0.01f));
    CHECK(First[1].Equals(FVector(0.0f, 0.0f, 100.0f), 0.01f));
    CHECK(First[2].Equals(FVector(0.0f, 0.0f, 200.0f), 0.01f));

    // A quarter about glTF's Z takes its up to its -X, the engine's +Y. The lower bone jumps 1 m and then 3 m along glTF's Z, the engine's X
    const TArray<FVector> Before = LMeshBonesTestLibrary::Pose(Mesh, 0, 0.499f);
    CHECK(Before[0].Equals(FVector(0.0f, 0.0f, 0.0f), 0.01f));
    const TArray<FVector> Half = LMeshBonesTestLibrary::Pose(Mesh, 0, 0.5f);
    CHECK(Half[0].Equals(FVector(100.0f, 0.0f, 0.0f), 0.01f));
    CHECK(Half[2].Equals(FVector(100.0f, 70.71f, 170.71f), 0.02f));
    const TArray<FVector> End = LMeshBonesTestLibrary::Pose(Mesh, 0, 1.0f);
    CHECK(End[1].Equals(FVector(300.0f, 0.0f, 100.0f), 0.01f));
    CHECK(End[2].Equals(FVector(300.0f, 100.0f, 100.0f), 0.01f));
    CHECK(LMeshBonesTestLibrary::Pose(Mesh, 0, 5.0f)[2].Equals(End[2]));
}

TEST_CASE("The place of the node that holds a skin does not count")
{
    const MTemporaryDirectory Directory;
    const FMeshData Mesh = LMeshImportTestLibrary::Load(LMeshBonesTestLibrary::SaveArm(Directory, R"(, "translation": [5, 5, 5], "scale": [2, 2, 2])"));
    CHECK(Mesh.Vertices[2].Position.Equals(FVector(0.0f, 0.0f, 200.0f), 0.01f));
    CHECK(LMeshBonesTestLibrary::Pose(Mesh, 0, 1.0f)[2].Equals(FVector(300.0f, 100.0f, 100.0f), 0.01f));
}

TEST_CASE("A clip keeps only the keys that its movement needs")
{
    // The turn is even, so its key in the middle goes. The jumps stay
    const MTemporaryDirectory Directory;
    const FMeshData Mesh = LMeshImportTestLibrary::Load(LMeshBonesTestLibrary::SaveArm(Directory));
    REQUIRE(Mesh.Clips[0].Tracks.Num() == 2);
    for (const FMeshTrack& Track : Mesh.Clips[0].Tracks)
    {
        CHECK(Track.RotationTimes.Num() == Track.Rotations.Num());
        CHECK(Track.LocationTimes.Num() == Track.Locations.Num());
        CHECK(Track.Rotations.Num() + Track.Locations.Num() == (Mesh.Nodes[Track.Node].Name == "Upper" ? 2 : 5));
    }
}

TEST_CASE("The box of a pose holds all corners that bones move")
{
    const MTemporaryDirectory Directory;
    const FMeshData Mesh = LMeshImportTestLibrary::Load(LMeshBonesTestLibrary::SaveArm(Directory));
    for (int32 Step = 0; Step <= 10; ++Step)
    {
        const float Seconds = static_cast<float>(Step) * 0.1f;
        TArray<FTransform> Pose = LMeshPosesLibrary::GetRestPose(Mesh);
        LMeshPosesLibrary::Sample(Mesh.Clips[0], Seconds, Pose);
        FVector Min;
        FVector Max;
        const TArray<FMatrix44> Nodes = LMeshPosesLibrary::GetNodeMatrices(Mesh, Pose);
        REQUIRE(LMeshPosesLibrary::GetBounds(Mesh, Nodes, Min, Max));
        for (const FVector& Corner : LMeshBonesTestLibrary::Pose(Mesh, 0, Seconds))
        {
            CHECK(FVector::Min(Corner, Min).Equals(Min, 0.01f));
            CHECK(FVector::Max(Corner, Max).Equals(Max, 0.01f));
        }
    }
}

TEST_CASE("Pieces without a skin follow their nodes when a clip moves them, and two skins share their bones")
{
    // A box on a hinge that a curve turns, and two skins with one bone each, which is the same
    const MTemporaryDirectory Directory;
    MGltfTestModel Model;
    const int32 Positions = Model.AddFloats({0, 0, 0, 0, 1, 0, 0, 0, 1}, 3);
    const int32 Joints = Model.AddJoints({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    const int32 Weights = Model.AddFloats({1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}, 4);
    const int32 Times = Model.AddFloats({0, 1}, 1);
    const int32 Curve = Model.AddFloats({0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0}, 3);
    const FMeshData Mesh = LMeshImportTestLibrary::Load(Model.Save(Directory.GetPath(), "Hinge",
        FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0, 1, 2]}}],
        "nodes": [{{"name": "Lid", "mesh": 0, "translation": [0, 1, 0]}}, {{"name": "A", "mesh": 1, "skin": 0}}, {{"name": "B", "mesh": 1, "skin": 1}}],
        "skins": [{{"joints": [0]}}, {{"joints": [0]}}],
        "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}}}]}},
        {{"primitives": [{{"attributes": {{"POSITION": {}, "JOINTS_0": {}, "WEIGHTS_0": {}}}}}]}}],
        "animations": [{{"samplers": [{{"input": {}, "output": {}, "interpolation": "CUBICSPLINE"}}],
        "channels": [{{"sampler": 0, "target": {{"node": 0, "path": "translation"}}}}]}}])",
            Positions, Positions, Joints, Weights, Times, Curve)));
    REQUIRE(Mesh.Vertices.Num() == 9);
    REQUIRE(Mesh.Bones.Num() == 1);
    REQUIRE(Mesh.Clips.Num() == 1);
    CHECK(Mesh.Clips[0].Name == "Clip 1");

    // Halfway from 1 m to 3 m along the curve, all pieces are 2 m up, also the corner that names no bone
    const TArray<FVector> Half = LMeshBonesTestLibrary::Pose(Mesh, 0, 0.5f);
    for (int32 First = 0; First < 9; First += 3)
    {
        CHECK(Half[First].Equals(FVector(0.0f, 0.0f, 200.0f), 0.1f));
        CHECK(Half[First + 1].Equals(FVector(0.0f, 0.0f, 300.0f), 0.1f));
        CHECK(Half[First + 2].Equals(FVector(100.0f, 0.0f, 200.0f), 0.1f));
    }

    // A curve starts slowly: at a quarter it is 1 + 2 * 0.15625 m up
    CHECK(LMeshBonesTestLibrary::Pose(Mesh, 0, 0.25f)[0].Equals(FVector(0.0f, 0.0f, 131.25f), 0.1f));
}

TEST_CASE("Bones and clips stay the same in a cooked file, and a damaged one is an error")
{
    const MTemporaryDirectory Directory;
    const FMeshData Mesh = LMeshImportTestLibrary::Load(LMeshBonesTestLibrary::SaveArm(Directory));
    TArray<uint8> Bytes = LCookedFileLibrary::WriteMesh(Mesh, 7);
    const TResult<FMeshData> Cooked = LCookedFileLibrary::ReadMesh(Bytes, 7);
    REQUIRE(Cooked.IsOk());
    REQUIRE(Cooked->Clips.Num() == 1);
    REQUIRE(Cooked->Weights.Num() == Mesh.Weights.Num());
    for (int32 Vertex = 0; Vertex < Mesh.Vertices.Num(); ++Vertex)
    {
        CHECK(LMeshBonesTestLibrary::Pose(*Cooked, 0, 0.7f)[Vertex] == LMeshBonesTestLibrary::Pose(Mesh, 0, 0.7f)[Vertex]);
    }
    FMeshData Broken = Mesh;
    Broken.Weights[0].Bones[0] = 9;
    Bytes = LCookedFileLibrary::WriteMesh(Broken, 7);
    CHECK(LCookedFileLibrary::ReadMesh(Bytes, 7).IsError());
    Broken = Mesh;
    Broken.Clips[0].Tracks[0].RotationTimes.Add(2.0f);
    Bytes = LCookedFileLibrary::WriteMesh(Broken, 7);
    CHECK(LCookedFileLibrary::ReadMesh(Bytes, 7).IsError());
}

TEST_CASE("A model without bones and clips has none in its mesh")
{
    const MTemporaryDirectory Directory;
    const FMeshData Mesh = LMeshImportTestLibrary::Load(LMeshImportTestLibrary::SaveTriangle(Directory, R"({"mesh": 0})"));
    CHECK(Mesh.Bones.IsEmpty());
    CHECK(Mesh.Weights.IsEmpty());
    CHECK(Mesh.Clips.IsEmpty());
}
