#include "Animation/Animators/Components/CAnimationLayerComponent.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "MAnimationTest.h"

/** The messages about Graph, each in a line */
static FString FindMixProblems(const FAnimationGraph& Graph)
{
    TArray<FGraphProblem> Problems;
    Graph.Check(Problems);
    FString Text;
    for (const FGraphProblem& Problem : Problems)
    {
        Text += FString::Format("{}: {}\n", Problem.Part, Problem.Message);
    }
    return Text;
}

/** Walk, then a slot, then the result */
static MAnimationGraphMaker MakeSlot()
{
    MAnimationGraphMaker Maker;
    Maker.Play("Walk");
    Maker.Add<FSlotNode>("Slot");
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Walk", "Slot");
    Maker.Wire("Slot", "Result");
    return Maker;
}

TEST_CASE("Animation mix: code plays a sequence over a slot, and what lies under it goes on")
{
    MAnimationTest Test;
    const MAnimationGraphMaker Maker = MakeSlot();
    CHECK(FindMixProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk0");
    (void)Listener.Take();

    // Nothing that the graph or the set does not have
    FPlayOver Arms;
    Arms.Slot = "Arms";
    CHECK_FALSE(LAnimatorsLibrary::PlayOver(Hero, "Attack", Arms));
    CHECK_FALSE(LAnimatorsLibrary::PlayOver(Hero, "Dance"));
    CHECK_FALSE(LAnimatorsLibrary::StopOver(Hero));

    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack"));
    CHECK(LAnimatorsLibrary::GetOver(Hero) == "Attack");
    Test.World->FixedUpdate(0.12f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack1");
    CHECK(Listener.Take() == "start:Attack ");
    Test.World->FixedUpdate(0.13f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk3");
    CHECK(Listener.Take().Contains("over:Attack "));
    CHECK(LAnimatorsLibrary::GetOver(Hero).IsEmpty());

    // Stopped early, and pushed away by another
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack"));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::StopOver(Hero));
    Test.World->FixedUpdate(0.01f);
    CHECK(Listener.Take().Contains("cancelled:Attack "));
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack"));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Hurt"));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Hurt0");
    CHECK(Listener.Take().Contains("cancelled:Attack "));
}

TEST_CASE("Animation mix: layers show something of their own")
{
    MAnimationTest Test;
    FAnimationSet Set;
    Set.Layers = {FString("Legs"), FString("Arms")};
    for (const FStringView Name : {FStringView("Walk"), FStringView("Attack")})
    {
        FAnimationSequence Sequence = MAnimationTest::MakeSequence(Name, Test.AddFlipbook(FString::Format("{}Legs", Name), 4), Name == "Walk");
        FSequencePicture& Arms = Sequence.Pictures.Emplace();
        Arms.Layer = "Arms";
        Arms.Flipbook = Test.AddFlipbook(FString::Format("{}Arms", Name), 4);
        FSequenceNotify& Box = Sequence.Notifies.Emplace();
        Box.Length = 0.4f;
        Box.Value.Set<FBoxNotify>().Name = FString(Name);
        Set.Sequences.Add(MoveTemp(Sequence));
    }
    MAnimationGraphMaker Maker;
    Maker.Play("Walk");
    Maker.Add<FSlotNode>("Slot").Name = "Arms";
    FLayersChoice& Choice = Maker.Add<FLayersNode>("Layers").Layers[0];
    Choice.Id = "ArmsPin";
    Choice.Layer = "Arms";
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Walk", "Slot");
    Maker.Wire("Walk", "Layers");
    Maker.Wire("Slot", "Layers", "ArmsPin");
    Maker.Wire("Layers", "Result");
    CHECK(FindMixProblems(Maker.Graph) == "");
    Maker.Graph.Set = Test.AddSet("Parts", Set);
    const FAssetId Graph = Test.AddGraph("Mix", Maker.Graph);
    const FEntity Hero = Test.Begin(FAssetId());
    Hero.EditComponent<CAnimatorComponent>().Graph = Graph;
    const FEntity Arms = Test.World->CreateEntity("Arms");
    Arms.AddComponent<CSpriteComponent>();
    Arms.AddComponent<CAnimationLayerComponent>().Layer = "Arms";
    REQUIRE(Arms.SetParent(Hero));

    // Walk runs once for both of its readers
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "WalkLegs1");
    CHECK(MAnimationTest::GetPiece(Arms) == "WalkArms1");
    CHECK(LAnimatorsLibrary::FindBoxes(Hero).Num() == 1);

    FPlayOver How;
    How.Slot = "Arms";
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack", How));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "WalkLegs2");
    CHECK(MAnimationTest::GetPiece(Arms) == "AttackArms0");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence == "Walk");
    CHECK(LAnimatorsLibrary::GetNow(Hero, "Arms").Sequence == "Attack");
    CHECK(LAnimatorsLibrary::GetNow(Hero, "Legs").Sequence == "Walk");
    CHECK(LAnimatorsLibrary::FindBoxes(Hero, "Walk").Num() == 1);
    CHECK(LAnimatorsLibrary::FindBoxes(Hero, "Attack").Num() == 1);

    // The arms come back to the step that the legs are at
    Test.World->FixedUpdate(0.4f);
    CHECK(MAnimationTest::GetPiece(Hero) == "WalkLegs2");
    CHECK(MAnimationTest::GetPiece(Arms) == "WalkArms2");
}
