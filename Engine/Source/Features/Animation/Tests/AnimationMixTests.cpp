#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationGraphs/Types/FAnimatorSave.h"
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

TEST_CASE("Animation mix: a sequence over a slot has a speed, a start and rounds of its own")
{
    MAnimationTest Test;
    const FEntity Hero = Test.Begin(MakeSlot());
    Test.World->FixedUpdate(0.01f);
    FPlayOver How;
    How.Speed = 2.0f;
    How.Loop = EAnimationLoop::Loop;
    How.Start = 0.1f;
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack", How));
    Test.World->FixedUpdate(0.02f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack1");
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack0");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Rounds == 1);
    CHECK(LAnimatorsLibrary::GetOver(Hero) == "Attack");

    // One that holds stays at its end, tells that once, and goes when code says so
    BAnimationListenerBehavior& Heard = MAnimationTest::Listen(Hero);
    How = FPlayOver();
    How.bHold = true;
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack", How));
    Test.World->FixedUpdate(0.5f);
    CHECK(Heard.Take().Contains("over:Attack "));
    Test.World->FixedUpdate(0.5f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack1");
    CHECK(Heard.Take().IsEmpty());
    CHECK(LAnimatorsLibrary::StopOver(Hero));
    Test.World->FixedUpdate(0.01f);
    CHECK(MAnimationTest::GetPiece(Hero).StartsWith("Walk"));
    CHECK_FALSE(Heard.Take().Contains("Attack"));
}

TEST_CASE("Animation mix: a save in the middle of a sequence over a slot goes on")
{
    MAnimationTest Test;
    const FEntity Hero = Test.Begin(MakeSlot());
    Test.World->FixedUpdate(0.01f);
    CHECK(LAnimatorsLibrary::PlayOver(Hero, "Attack"));
    Test.World->FixedUpdate(0.12f);
    const FAnimatorSave Before = LAnimatorsLibrary::Save(Hero);
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FAnimatorSave>();
    const FString Text = LDataFilesLibrary::Write(Struct, &Before);
    FAnimatorSave Saved;
    REQUIRE(LDataFilesLibrary::Read(Struct, &Saved, Text, "Save").IsOk());
    const FEntity Other = Test.AddHero(FAssetId());
    Other.EditComponent<CAnimatorComponent>().Graph = Hero.GetComponent<CAnimatorComponent>().Graph;
    CHECK(LAnimatorsLibrary::Restore(Other, Saved));
    CHECK(LAnimatorsLibrary::GetOver(Other) == "Attack");
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Other) == "Attack1");
    CHECK(LAnimatorsLibrary::GetNow(Other).Time == doctest::Approx(LAnimatorsLibrary::GetNow(Hero).Time));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Other) == MAnimationTest::GetPiece(Hero));
    CHECK(MAnimationTest::GetPiece(Other).Contains("Walk"));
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

TEST_CASE("Animation mix: a random choice comes each round, and is the same each time that the game starts so")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Play("Attack");
    Maker.Play("Hurt");
    FRandomNode& Random = Maker.Add<FRandomNode>("Random");
    Random.Choices[0].Id = "A";
    Random.Choices[1].Id = "B";
    Random.Choices[1].Weight = 3.0f;
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Attack", "Random", "A");
    Maker.Wire("Hurt", "Random", "B");
    Maker.Wire("Random", "Result");
    CHECK(FindMixProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);

    // 0.2 s for each, of which 400 fit into 80 s
    int32 Attacks = 0;
    int32 Hurts = 0;
    for (int32 Step = 0; Step < 1600; ++Step)
    {
        Test.World->FixedUpdate(0.05f);
        const FString Heard = Listener.Take();
        Attacks += Heard.Contains("start:Attack") ? 1 : 0;
        Hurts += Heard.Contains("start:Hurt") ? 1 : 0;
    }
    CHECK(Attacks + Hurts >= 398);
    CHECK(Attacks + Hurts <= 401);
    CHECK(Attacks > 60);
    CHECK(Attacks < 140);
}

TEST_CASE("Animation mix: a select shows the first input whose rules hold")
{
    const auto Show = [](ESelectOthers Others)
    {
        MAnimationTest Test;
        MAnimationGraphMaker Maker;
        Maker.Value("Armed", EValueKind::Flag);
        Maker.Play("Idle");
        Maker.Play("Walk");
        FSelectNode& Select = Maker.Add<FSelectNode>("Select");
        Select.Others = Others;
        Select.Choices[0].Id = "A";
        MAnimationGraphMaker::AddRule(Select.Choices[0].Rules, "Armed");
        Maker.Add<FResultNode>("Result");
        Maker.Wire("Idle", "Select", "A");
        Maker.Wire("Walk", "Select", "Otherwise");
        Maker.Wire("Select", "Result");
        CHECK(FindMixProblems(Maker.Graph) == "");
        const FEntity Hero = Test.Begin(Maker);
        Test.World->FixedUpdate(0.12f);
        CHECK(MAnimationTest::GetPiece(Hero) == "Walk1");
        CHECK(LAnimatorsLibrary::SetFlag(Hero, "Armed", true));
        Test.World->FixedUpdate(0.05f);
        CHECK(MAnimationTest::GetPiece(Hero) == (Others == ESelectOthers::GoOn ? "Idle1" : "Idle0"));
        Test.World->FixedUpdate(0.1f);
        CHECK(LAnimatorsLibrary::SetFlag(Hero, "Armed", false));
        Test.World->FixedUpdate(0.05f);
        return MAnimationTest::GetPiece(Hero);
    };
    CHECK(Show(ESelectOthers::StartAnew) == "Walk0");
    CHECK(Show(ESelectOthers::GoOn) == "Walk3");
    CHECK(Show(ESelectOthers::Wait) == "Walk1");
}

TEST_CASE("Animation mix: a state uses the result of a machine above")
{
    // The legs are a machine of their own, and the attack takes only the arms
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Value("Attack", EValueKind::Flag);
    Maker.Add<FStateMachineNode>("Legs").Name = "Legs";
    Maker.Add<FEntryNode>("LegsEntry", "Legs");
    Maker.State("Walk", "Legs");
    (void)Maker.Arrow("LegsEntry", "Walk");
    Maker.Machine("Body");
    Maker.Add<FStateNode>("Free", "Body").Name = "Free";
    Maker.Add<FUseResultNode>("Use", "Free").Of = "Legs";
    Maker.Add<FResultNode>("FreeResult", "Free");
    Maker.Wire("Use", "FreeResult");
    Maker.State("Attack", "Body");
    (void)Maker.Arrow("BodyEntry", "Free");
    (void)Maker.ArrowIf("Free", "Attack", "Attack");
    (void)Maker.ArrowIf("Attack", "Free", "Attack", EComparison::NotEqual);
    CHECK(FindMixProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk1");
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Free"));
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Walk"));
    CHECK(LAnimationGraphStatesLibrary::GetStateText(Hero.GetComponent<CAnimationGraphStateComponent>()) == "Walk, Free");
    CHECK(LAnimatorsLibrary::SetFlag(Hero, "Attack", true));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack0");

    // What cannot work says why
    Maker.Graph.Nodes.FindByPredicate([](const FAnimationGraphNode& Each) { return Each.Id == "Use"; })->Value.Find<FUseResultNode>()->Of = "Body";
    CHECK(FindMixProblems(Maker.Graph).Contains("Use: Body needs what lies here itself, so it cannot give it a result"));
    Maker.Graph.Nodes.FindByPredicate([](const FAnimationGraphNode& Each) { return Each.Id == "Use"; })->Value.Find<FUseResultNode>()->Of = "Arms";
    CHECK(FindMixProblems(Maker.Graph).Contains("Use: No state machine or slot on a level above is called Arms"));
}

TEST_CASE("Animation mix: an Animator can ignore the time scale of the game")
{
    MAnimationTest Test;
    const FEntity Hero = Test.Begin(Test.AddMovesSet());
    const FEntity Other = Test.AddHero(Hero.GetComponent<CAnimatorComponent>().Set);
    Hero.EditComponent<CAnimatorComponent>().Sequence = "Walk";
    Hero.EditComponent<CAnimatorComponent>().bIgnoreTimeScale = true;
    Other.EditComponent<CAnimatorComponent>().Sequence = "Walk";
    Test.World->FixedUpdate(0.0f);

    // A frame of 0.25 s in a game that stands still
    Test.GetSession().RunPhase(EFramePhase::BeginFrame, 0.25f);
    Test.World->Update(0.0f, 0.0f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk2");
    CHECK(MAnimationTest::GetPiece(Other) == "Walk0");
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk2");
    CHECK(MAnimationTest::GetPiece(Other) == "Walk1");
}
