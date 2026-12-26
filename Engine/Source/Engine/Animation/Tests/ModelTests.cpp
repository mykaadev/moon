#include "Animators/Components/FAnimatorPoseComponent.h"
#include "Clips/Components/ClipComponents.h"
#include "Clips/Library/FBoneAttachments.h"
#include "Clips/MBoneAttachments.h"
#include "MAnimationTest.h"
#include "Meshes/Data/FMeshPose.h"
#include "Poses/Library/FPoseRates.h"
#include "Rendering/RenderingTypes.h"

/** A model with the bones Hips and Arm, the arm first when bArmFirst. Its clips take 1 second: Idle at 0, Run at X 100, and Rise, which goes up by 100 and lifts the arm */
static FMeshData MakeModel(bool bArmFirst = false)
{
    FMeshData Mesh;
    Mesh.Vertices.SetNum(3);
    Mesh.Vertices[1].Position = FVector(10.0f, 0.0f, 0.0f);
    Mesh.Vertices[2].Position = FVector(0.0f, 10.0f, 0.0f);
    Mesh.Indices = {0, 1, 2};
    Mesh.Sections.Emplace().IndexCount = 3;
    Mesh.Nodes.SetNum(2);
    const int32 Hips = bArmFirst ? 1 : 0;
    const int32 Arm = 1 - Hips;
    Mesh.Nodes[Hips].Name = "Hips";
    Mesh.Nodes[Arm].Name = "Arm";
    Mesh.Bones.Emplace().Node = Hips;
    Mesh.Weights.SetNum(3);
    const auto AddClip = [&Mesh, Hips, Arm](FStringView Name, const FVector& From, const FVector& To)
    {
        FMeshClip& Clip = Mesh.Clips.Emplace();
        Clip.Name = FString(Name);
        Clip.Length = 1.0f;
        for (const int32 Node : {Hips, Arm})
        {
            FMeshTrack& Track = Clip.Tracks.Emplace();
            Track.Node = Node;
            Track.LocationTimes = {0, 1};
            Track.Locations = {From, To};
        }
    };
    AddClip("Idle", FVector(), FVector());
    AddClip("Run", FVector(100.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f));
    AddClip("Rise", FVector(), FVector(0.0f, 0.0f, 100.0f));
    return Mesh;
}

/** A sequence that plays the clip of its own name */
static void AddSequence(FAnimationSet& Set, FStringView Name, bool bLoop = true)
{
    FAnimationSequence& Sequence = Set.Sequences.Emplace();
    Sequence.Name = FString(Name);
    Sequence.Clip = FString(Name);
    Sequence.bLoop = bLoop;
}

/** Writes a set with the sequences Idle, Run and Rise, the last without a loop, and the graph of Maker when it has nodes. The entity then has the model */
static MEntity BeginModel(MAnimationTest& Test, MAnimationGraphMaker* Maker = nullptr)
{
    const FAssetId Model = FAssetId::New();
    FAnimationSet Set;
    Set.Model = Model;
    AddSequence(Set, "Idle");
    AddSequence(Set, "Run");
    AddSequence(Set, "Rise", false);
    const FAssetId SetId = Test.AddSet("Model", Set);
    FAssetId GraphId;
    if (Maker != nullptr)
    {
        Maker->Graph.Set = SetId;
        GraphId = Test.AddGraph("Graph", Maker->Graph);
    }
    const MEntity Hero = Test.Begin(SetId);
    Test.GetLoader().AddMeshData(Model, MakeModel());
    Hero.RemoveComponent<FSpriteComponent>();
    Hero.AddComponent<FStaticMeshComponent>().Mesh = Model;
    Hero.EditComponent<FAnimatorComponent>().Graph = GraphId;
    return Hero;
}

/** Where the hips of Entity are in the picture after a step of Seconds; far below when it is in no pose */
static FVector Step(MAnimationTest& Test, MEntity Entity, float Seconds)
{
    Test.World->FixedUpdate(Seconds);
    Test.World->Update(Seconds);
    const FPoseComponent* const Pose = Entity.FindComponent<FPoseComponent>();
    return Pose != nullptr && Pose->Pose.IsValid() ? Pose->Pose->Nodes[0].Location : FVector(0.0f, 0.0f, -1000.0f);
}

TEST_CASE("An Animator plays the clips of a model, and frames show what is between two steps")
{
    MAnimationTest Test;
    const MEntity Hero = BeginModel(Test);
    MAnimationListener& Heard = MAnimationTest::Listen(Hero);
    FAnimators::Play(Hero, "Rise");
    CHECK(Step(Test, Hero, 0.25f).Z == doctest::Approx(25.0f));
    CHECK(Heard.Take() == "start:Rise ");
    Test.World->FixedUpdate(0.25f);
    Test.World->Update(0.1f, 0.5f);
    CHECK(Hero.GetComponent<FPoseComponent>().Pose->Nodes[0].Location.Z == doctest::Approx(37.5f));
    CHECK(Step(Test, Hero, 0.75f).Z == doctest::Approx(100.0f));
    CHECK(Heard.Take() == "done:Rise ");

    // What stands still keeps its pose, and costs nothing more
    (void)Step(Test, Hero, 0.25f);
    const FMeshPose* const Kept = Hero.GetComponent<FPoseComponent>().Pose.Get();
    (void)Step(Test, Hero, 0.25f);
    CHECK(Hero.GetComponent<FPoseComponent>().Pose.Get() == Kept);

    // Without the Animator the mesh is at rest again
    Hero.RemoveComponent<FAnimatorComponent>();
    CHECK(Step(Test, Hero, 0.25f).Z == -1000.0f);
}

TEST_CASE("An arrow blends the old state into the new one, and one that comes in between does not jump")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Value("Runs", EValueKind::Flag);
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    Maker.State("Run", "Moves");
    Maker.Arrow("MovesEntry", "Idle");
    Maker.ArrowIf("Idle", "Run", "Runs").Blend = 0.4f;
    Maker.ArrowIf("Run", "Idle", "Runs", EComparison::Equal, "false").Blend = 0.4f;
    const MEntity Hero = BeginModel(Test, &Maker);
    CHECK(Step(Test, Hero, 0.1f).X == 0.0f);
    CHECK(FAnimators::SetFlag(Hero, "Runs", true));

    // It starts and ends slowly
    CHECK(Step(Test, Hero, 0.1f).X == doctest::Approx(15.625f));
    CHECK(Step(Test, Hero, 0.1f).X == doctest::Approx(50.0f));
    CHECK(FAnimators::IsIn(Hero, "Run"));

    // Back in the middle: it goes on from where it is
    CHECK(FAnimators::SetFlag(Hero, "Runs", false));
    CHECK(Step(Test, Hero, 0.001f).X == doctest::Approx(50.0f).epsilon(0.01f));
    CHECK(Step(Test, Hero, 0.199f).X == doctest::Approx(25.0f));
    CHECK(Step(Test, Hero, 0.2f).X == doctest::Approx(0.0f));
    CHECK(Step(Test, Hero, 0.2f).X == doctest::Approx(0.0f));
}

TEST_CASE("An arrow at the end begins to blend before it, and the clip goes on under it")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Machine("Moves");
    Maker.State("Rise", "Moves");
    Maker.State("Idle", "Moves");
    Maker.Arrow("MovesEntry", "Rise");
    Maker.ArrowAtEnd("Rise", "Idle").Blend = 0.5f;
    const MEntity Hero = BeginModel(Test, &Maker);
    CHECK(Step(Test, Hero, 0.4f).Z == doctest::Approx(40.0f));
    CHECK(FAnimators::IsIn(Hero, "Rise"));

    // Half a second before its end, in the middle of the step: 0.25 s of 0.5 s are over then
    CHECK(Step(Test, Hero, 0.35f).Z == doctest::Approx(37.5f));
    CHECK(FAnimators::IsIn(Hero, "Idle"));
    CHECK(Step(Test, Hero, 0.25f).Z == doctest::Approx(0.0f));
}

TEST_CASE("What code plays over a slot comes and goes softly")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Play("Idle");
    Maker.Add<FSlotNode>("Slot").Blend = 0.2f;
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Idle", "Slot");
    Maker.Wire("Slot", "Result");
    const MEntity Hero = BeginModel(Test, &Maker);
    (void)Step(Test, Hero, 0.1f);
    CHECK(FAnimators::PlayOver(Hero, "Run"));
    CHECK(Step(Test, Hero, 0.1f).X == doctest::Approx(50.0f));
    CHECK(Step(Test, Hero, 0.1f).X == doctest::Approx(100.0f));
    CHECK(FAnimators::StopOver(Hero));
    CHECK(Step(Test, Hero, 0.1f).X == doctest::Approx(50.0f));
    CHECK(Step(Test, Hero, 0.1f).X == doctest::Approx(0.0f));
}

TEST_CASE("A clip of another model moves the bones of the same names")
{
    MAnimationTest Test;
    const FAssetId Other = FAssetId::New();
    const FAssetId Model = FAssetId::New();
    FAnimationSet Set;
    Set.Model = Model;
    AddSequence(Set, "Rise");
    Set.Sequences[0].Model = Other;
    const MEntity Hero = Test.Begin(Test.AddSet("Model", Set));
    FMeshData Own = MakeModel(true);
    Own.Clips.Clear();
    Test.GetLoader().AddMeshData(Model, MoveTemp(Own));
    FMeshData Bringer = MakeModel();
    Bringer.Clips[2].Tracks[1].Locations[1] = FVector(0.0f, 7.0f, 0.0f);
    Test.GetLoader().AddMeshData(Other, MoveTemp(Bringer));
    Hero.AddComponent<FStaticMeshComponent>().Mesh = Model;
    (void)Step(Test, Hero, 0.5f);
    const TArray<FTransform>& Nodes = Hero.GetComponent<FPoseComponent>().Pose->Nodes;
    CHECK(Nodes[0].Location.Y == doctest::Approx(3.5f));
    CHECK(Nodes[1].Location.Z == doctest::Approx(50.0f));
}

TEST_CASE("What is attached to a bone follows an Animator within the same step")
{
    MAnimationTest Test;
    const MEntity Hero = BeginModel(Test);
    (void)Test.World->AddSubsystem<MBoneAttachments>(ETickGroup::Late);
    const MEntity Sword = Test.World->CreateEntity("Sword");
    Sword.SetParent(Hero);
    CHECK(FBoneAttachments::Attach(Sword, "Hips"));
    FAnimators::Play(Hero, "Rise");
    (void)Step(Test, Hero, 0.5f);
    CHECK(Sword.GetComponent<FTransformComponent>().World.Location.Z == doctest::Approx(50.0f));
}

TEST_CASE("A model that nobody sees plays on without a new pose, and is in the right one once it shows")
{
    MAnimationTest Test;
    const MEntity Hero = BeginModel(Test);
    MAnimationListener& Heard = MAnimationTest::Listen(Hero);
    (void)Step(Test, Hero, 0.25f);
    (void)Heard.Take();
    Hero.EditComponent<FStaticMeshComponent>().bVisible = false;
    FAnimators::Play(Hero, "Rise");
    CHECK(Step(Test, Hero, 0.25f).Z == doctest::Approx(0.0f));
    CHECK(Step(Test, Hero, 0.25f).Z == doctest::Approx(0.0f));
    CHECK(Heard.Take() == "start:Rise ");
    Hero.EditComponent<FStaticMeshComponent>().bVisible = true;
    Test.World->Update(0.1f, 0.5f);
    CHECK(Hero.GetComponent<FPoseComponent>().Pose->Nodes[0].Location.Z == doctest::Approx(50.0f));
    CHECK(Step(Test, Hero, 0.25f).Z == doctest::Approx(75.0f));
}

TEST_CASE("A model that is far away takes fewer poses, and moves softly between them")
{
    MAnimationTest Test;
    const MEntity Hero = BeginModel(Test);
    FSceneView View;
    View.Eye = FVector(-100000.0f, 0.0f, 0.0f);
    FAnimators::Play(Hero, "Rise");
    const float Seconds = 1.0f / 60.0f;
    const FAnimatorPoseComponent* Pose = nullptr;
    float Last = 0.0f;
    int32 Made = 0;
    for (int32 Index = 1; Index <= 40; ++Index)
    {
        Test.World->AddToView(View);
        const float Now = Step(Test, Hero, Seconds).Z;
        const float Late = static_cast<float>(Index) * Seconds * 100.0f - Now;
        CHECK(Now >= Last);
        CHECK(Late >= -0.01f);
        CHECK(Late <= 100.0f * Seconds * static_cast<float>(FPoseRates::MostSteps) + 0.01f);
        Pose = Hero.FindComponent<FAnimatorPoseComponent>();
        Made += Pose->StepsPassed == 0 ? 1 : 0;
        Last = Now;
    }
    CHECK(Made < 16);

    // Close to an eye it takes one in each step again
    View.Eye = FVector(-200.0f, 0.0f, 0.0f);
    for (int32 Index = 0; Index < 8; ++Index)
    {
        Test.World->AddToView(View);
        Last = Step(Test, Hero, Seconds).Z;
    }
    CHECK(Last == doctest::Approx(80.0f));
}
