#include "Animation/AnimationGraphs/Types/PoseNodes.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Poses/Libraries/LPoseLimbsLibrary.h"
#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "MAnimationTest.h"

// The nodes of the model below, by their places
static constexpr int32 Hips = 0;
static constexpr int32 Spine = 1;
static constexpr int32 Arm = 2;
static constexpr int32 Forearm = 3;
static constexpr int32 Hand = 4;
static constexpr int32 Leg = 5;

/** A model whose hips have a leg and a spine, and the spine an arm of 30 and 20 cm that hangs down */
static FMeshData MakeBody()
{
    FMeshData Mesh;
    Mesh.Vertices.SetNum(3);
    Mesh.Vertices[1].Position = FVector(10.0f, 0.0f, 0.0f);
    Mesh.Vertices[2].Position = FVector(0.0f, 10.0f, 0.0f);
    Mesh.Indices = {0, 1, 2};
    Mesh.BoundsMax = FVector(10.0f, 10.0f, 0.0f);
    const auto AddNode = [&Mesh](FStringView Name, int32 Parent, const FVector& Place)
    {
        FMeshNode& Node = Mesh.Nodes.Emplace();
        Node.Name = FString(Name);
        Node.Parent = Parent;
        Node.Transform.Location = Place;
    };
    AddNode("Hips", IndexNone, FVector(0.0f, 0.0f, 50.0f));
    AddNode("Spine", Hips, FVector(0.0f, 0.0f, 50.0f));
    AddNode("Arm", Spine, FVector(0.0f, 20.0f, 0.0f));
    AddNode("Forearm", Arm, FVector(0.0f, 0.0f, -30.0f));
    AddNode("Hand", Forearm, FVector(0.0f, 0.0f, -20.0f));
    AddNode("Leg", Hips, FVector(0.0f, 10.0f, 0.0f));
    Mesh.Bones.Emplace().Node = Hips;
    Mesh.Weights.SetNum(3);
    return Mesh;
}

/** Adds a clip of Length seconds that moves all of the body from X From to X To, on each of its nodes */
static void AddMove(FMeshData& Mesh, FStringView Name, float From, float To, float Length = 1.0f)
{
    FMeshClip& Clip = Mesh.Clips.Emplace();
    Clip.Name = FString(Name);
    Clip.Length = Length;
    for (int32 Node = 0; Node < Mesh.Nodes.Num(); ++Node)
    {
        FMeshTrack& Track = Clip.Tracks.Emplace();
        Track.Node = Node;
        Track.LocationTimes.Add(0.0f);
        Track.LocationTimes.Add(Length);
        for (const float X : TArray<float>({From, To}))
        {
            Track.Locations.Add(Mesh.Nodes[Node].Transform.Location + FVector(X, 0.0f, 0.0f));
        }
    }
}

/** An entity that shows Mesh and runs the graph of Maker, with a sequence for each clip */
static FEntity BeginBody(MAnimationTest& Test, MAnimationGraphMaker& Maker, FMeshData Mesh)
{
    FAnimationSet Set;
    Set.Model = FAssetId::New();
    for (const FMeshClip& Clip : Mesh.Clips)
    {
        FAnimationSequence& Sequence = Set.Sequences.Emplace();
        Sequence.Name = Clip.Name;
        Sequence.Clip = Clip.Name;
        Sequence.bLoop = Clip.Name != "Hit";
    }
    Maker.Graph.Set = Test.AddSet("Body", Set);
    const FAssetId Graph = Test.AddGraph("Graph", Maker.Graph);
    const FEntity Hero = Test.Begin(Maker.Graph.Set);
    Test.GetLoader().AddMeshData(Set.Model, MoveTemp(Mesh));
    Hero.RemoveComponent<CSpriteComponent>();
    Hero.AddComponent<CStaticMeshComponent>().Mesh = Set.Model;
    Hero.EditComponent<CAnimatorComponent>().Graph = Graph;
    return Hero;
}

/** Where the nodes of Entity are, each relative to its parent, after a step of Seconds */
static TArray<FTransform> StepBody(MAnimationTest& Test, FEntity Entity, float Seconds)
{
    Test.World->FixedUpdate(Seconds);
    Test.World->Update(Seconds);
    const CPoseComponent* const Pose = Entity.FindComponent<CPoseComponent>();
    REQUIRE(Pose != nullptr);
    REQUIRE(Pose->Pose.IsValid());
    return Pose->Pose->Nodes;
}

TEST_CASE("An arm gets to its target, keeps its lengths and the way of the hand, and does not flip")
{
    const FMeshData Mesh = MakeBody();
    const auto GetPlace = [&Mesh](const TArray<FTransform>& Pose, int32 Node) { return LMeshPosesLibrary::GetNodePlace(Mesh, Pose, Node); };
    const FQuat Turned = FQuat::FromAxisAngle(FVector::Up(), 0.7f);
    FVector Last;
    for (int32 Index = 0; Index <= 60; ++Index)
    {
        // Around the shoulder, which is at 0, 20, 100 before the hips turn
        const float Angle = -1.2f + 0.04f * static_cast<float>(Index);
        TArray<FTransform> Pose = LMeshPosesLibrary::GetRestPose(Mesh);
        Pose[Hips].Rotation = Turned;
        Pose[Hand].Rotation = FQuat::FromAxisAngle(FVector::Forward(), 0.3f);
        const FVector Shoulder = GetPlace(Pose, Arm).Location;
        const FQuat HandTurn = GetPlace(Pose, Hand).Rotation;
        const FVector Target = Shoulder + Turned.RotateVector(FVector(LMathLibrary::Cos(Angle), 0.2f, LMathLibrary::Sin(Angle)) * 38.0f);
        LPoseLimbsLibrary::Reach(Mesh, Pose, Hand, Target, FVector(0.0f, 0.0f, -1.0f));
        CHECK((GetPlace(Pose, Hand).Location - Target).Length() < 0.05f);
        CHECK((GetPlace(Pose, Forearm).Location - Shoulder).Length() == doctest::Approx(30.0f));
        CHECK(GetPlace(Pose, Hand).Rotation.Equals(HandTurn, 0.001f));
        CHECK(GetPlace(Pose, Leg).Location.Equals(GetPlace(LMeshPosesLibrary::GetRestPose(Mesh), Leg).Location, 20.0f));
        const FVector Elbow = GetPlace(Pose, Forearm).Location;
        CHECK((Index == 0 || (Elbow - Last).Length() < 4.0f));
        Last = Elbow;
    }

    // Too far away it points there, and a target in the shoulder changes nothing bad
    TArray<FTransform> Pose = LMeshPosesLibrary::GetRestPose(Mesh);
    LPoseLimbsLibrary::Reach(Mesh, Pose, Hand, FVector(500.0f, 20.0f, 100.0f), FVector());
    CHECK((GetPlace(Pose, Hand).Location - FVector(50.0f, 20.0f, 100.0f)).Length() < 0.1f);
    LPoseLimbsLibrary::Reach(Mesh, Pose, Hand, FVector(0.0f, 20.0f, 100.0f), FVector());
    CHECK(LMathLibrary::IsFinite(GetPlace(Pose, Hand).Location.X));

    // One without two bones above it stays
    const TArray<FTransform> Before = Pose;
    LPoseLimbsLibrary::Reach(Mesh, Pose, Spine, FVector(500.0f, 0.0f, 0.0f), FVector());
    CHECK(Pose == Before);
}

TEST_CASE("A blend space mixes by a value, keeps its clips at the same part of the round, and lets the strongest one lead")
{
    FMeshData Mesh = MakeBody();
    AddMove(Mesh, "Idle", 0.0f, 0.0f, 2.0f);
    AddMove(Mesh, "Walk", 0.0f, 100.0f, 1.0f);
    AddMove(Mesh, "Run", 0.0f, 300.0f, 0.5f);
    AddMove(Mesh, "Glide", 0.0f, 0.0f, 0.03f);
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Value("Speed", EValueKind::Number);
    FBlendSpaceNode& Moves = Maker.Add<FBlendSpaceNode>("Moves");
    Moves.Value = "Speed";
    Moves.Smooth = 0.0f;
    for (const FStringView Name : TArray<FStringView>({"Idle", "Walk", "Run", "Glide"}))
    {
        FBlendPoint& Point = Moves.Points.Emplace();
        Point.Sequence = FString(Name);
        Point.At.X = 100.0f * static_cast<float>(Moves.Points.Num() - 1);
    }
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Moves", "Result");
    const FEntity Hero = BeginBody(Test, Maker, MoveTemp(Mesh));
    BAnimationListenerBehavior& Heard = MAnimationTest::Listen(Hero);
    CHECK(StepBody(Test, Hero, 0.1f)[Hips].Location.X == 0.0f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Idle");

    // A half of each: a round takes 0.75 s then, and both are at 0.05 + 0.15 / 0.75 of theirs
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 150.0f));
    CHECK(StepBody(Test, Hero, 0.15f)[Hips].Location.X == doctest::Approx(0.25f * 200.0f));
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 200.0f));
    CHECK(StepBody(Test, Hero, 0.05f)[Hips].Location.X == doctest::Approx(0.35f * 300.0f));
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Run");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(0.175f));

    // Just past the middle the one that leads stays
    (void)Heard.Take();
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 148.0f));
    (void)StepBody(Test, Hero, 0.01f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Run");
    CHECK(Heard.Take().IsEmpty());

    // On the way to a clip that is only a pose, the run goes as fast as ever
    const float Before = LAnimatorsLibrary::GetNow(Hero).Time;
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 260.0f));
    (void)StepBody(Test, Hero, 0.05f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Run");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(Before + 0.05f));
}

TEST_CASE("Arms strike from a bone on while the legs walk, and come and go without a jump")
{
    FMeshData Mesh = MakeBody();
    AddMove(Mesh, "Walk", 10.0f, 10.0f);
    AddMove(Mesh, "Hit", 110.0f, 110.0f);
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Play("Walk");
    FSlotNode& Slot = Maker.Add<FSlotNode>("Arms");
    Slot.Name = "Arms";
    Slot.Blend = 0.2f;
    Maker.Add<FLayerFromBoneNode>("Layer").Bone = "Spine";
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Walk", "Layer");
    Maker.Wire("Arms", "Layer", "Layer");
    Maker.Wire("Layer", "Result");
    const FEntity Hero = BeginBody(Test, Maker, MoveTemp(Mesh));
    TArray<FTransform> Nodes = StepBody(Test, Hero, 0.1f);
    CHECK(Nodes[Arm].Location.X == doctest::Approx(10.0f));
    FPlayOver How;
    How.Slot = "Arms";
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Hit", How));

    // Nothing is linked to the slot, so what plays over it comes from the walk and goes back to it
    Nodes = StepBody(Test, Hero, 0.1f);
    CHECK(Nodes[Arm].Location.X == doctest::Approx(60.0f));
    CHECK(Nodes[Leg].Location.X == doctest::Approx(10.0f));
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Walk");
    CHECK(LAnimatorsLibrary::GetNow(Hero, "Spine").Sequence == "Hit");
    Nodes = StepBody(Test, Hero, 0.3f);
    CHECK(Nodes[Arm].Location.X == doctest::Approx(110.0f));
    CHECK(Nodes[Leg].Location.X == doctest::Approx(10.0f));
    (void)StepBody(Test, Hero, 0.55f);
    Nodes = StepBody(Test, Hero, 0.1f);
    CHECK(LAnimatorsLibrary::GetOver(Hero, "Arms").IsEmpty());
    CHECK(Nodes[Arm].Location.X == doctest::Approx(60.0f));
    CHECK(StepBody(Test, Hero, 0.1f)[Arm].Location.X == doctest::Approx(10.0f));
    CHECK(LAnimatorsLibrary::GetNow(Hero, "Spine").Sequence == "Walk");
}
