#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationGraphs/Types/FAnimatorSave.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "MAnimationTest.h"

/** A machine with the states Idle and Walk, joined by the number Speed, in that order */
static MAnimationGraphMaker MakeMoves()
{
    MAnimationGraphMaker Maker;
    Maker.Value("Speed", EValueKind::Number);
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    Maker.State("Walk", "Moves");
    (void)Maker.Arrow("MovesEntry", "Idle");
    (void)Maker.ArrowIf("Idle", "Walk", "Speed", EComparison::More, "10");
    (void)Maker.ArrowIf("Walk", "Idle", "Speed", EComparison::AtMost, "10");
    return Maker;
}

/** The messages about Graph, each in a line */
static FString FindProblems(const FAnimationGraph& Graph)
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

TEST_CASE("Animation graph: values take a machine from state to state")
{
    MAnimationTest Test;
    const MAnimationGraphMaker Maker = MakeMoves();
    CHECK(FindProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK(Listener.Take() == "in:Idle start:Idle ");
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Idle"));
    Test.World->FixedUpdate(0.1f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle1");

    // The step in which the rule holds moves the new state on already
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 50.0f));
    CHECK_FALSE(LAnimatorsLibrary::SetNumber(Hero, "Sped", 50.0f));
    CHECK_FALSE(LAnimatorsLibrary::SetFlag(Hero, "Speed", true));
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk1");
    CHECK(Listener.Take() == "out:Idle in:Walk start:Walk ");
    CHECK(LAnimatorsLibrary::GetStates(Hero) == TArray<FString>{"Walk"});
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(0.15f));

    // What it waits for, in words
    CHECK(LAnimatorsLibrary::Explain(Hero) == TArray<FString>{"Walk \xE2\x86\x92 Idle waits for Speed \xE2\x89\xA4 10 (50 now)"});

    // For tools: where that arrow leads to, and the one that led here
    const CAnimationGraphStateComponent& State = Hero.GetComponent<CAnimationGraphStateComponent>();
    const TArray<FAnimationGraphWay> Ways = LAnimationGraphStatesLibrary::FindWays(State, Hero);
    REQUIRE(Ways.Num() == 1);
    REQUIRE(Ways[0].To != IndexNone);
    CHECK(State.Program->Nodes[Ways[0].To].Name == "Idle");
    const FAnimationMemory* const Machine = State.Memories.FindByPredicate([](const FAnimationMemory& Each) { return Each.Arrow != IndexNone; });
    REQUIRE(Machine != nullptr);
    CHECK(State.Program->Nodes[State.Program->Arrows[Machine->Arrow].To].Name == "Walk");

    // Each state starts anew
    CHECK(LAnimatorsLibrary::SetValue(Hero, "Speed", "0").IsOk());
    CHECK(LAnimatorsLibrary::SetValue(Hero, "Speed", "fast").IsError());
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
}

TEST_CASE("Animation graph: a sequence can play between two states, and be cut short")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Value("Speed", EValueKind::Number);
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    Maker.State("Walk", "Moves");
    (void)Maker.Arrow("MovesEntry", "Idle");
    Maker.ArrowIf("Idle", "Walk", "Speed", EComparison::More, "10").Between = "Land";
    (void)Maker.ArrowIf("Walk", "Idle", "Speed", EComparison::AtMost, "10");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.06f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Land0");
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Walk"));
    CHECK(Listener.Take() == "out:Idle in:Walk start:Land ");
    Test.World->FixedUpdate(0.06f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk0");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(0.02f));
    CHECK(Listener.Take() == "start:Walk done:Land ");

    // Cut short in the middle
    CHECK(LAnimatorsLibrary::Go(Hero, "Idle"));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Land0");
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 0.0f));
    Test.World->FixedUpdate(0.04f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
}

TEST_CASE("Animation graph: a state can hold a machine, and code can go into it")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Air", EValueKind::Flag);
    Maker.Add<FStateNode>("InAir", "Moves").Name = "InAir";
    Maker.Machine("Flight", "InAir");
    Maker.State("Hurt", "Flight");
    Maker.State("Land", "Flight");
    (void)Maker.Arrow("FlightEntry", "Hurt");
    (void)Maker.ArrowIf("Hurt", "Land", "Speed", EComparison::More, "10");
    (void)Maker.ArrowIf("Idle", "InAir", "Air");
    (void)Maker.ArrowIf("InAir", "Idle", "Air", EComparison::Equal, "false");
    CHECK(FindProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(LAnimatorsLibrary::SetFlag(Hero, "Air", true));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::GetStates(Hero) == TArray<FString>{"InAir", "Hurt"});
    CHECK(MAnimationTest::GetPiece(Hero) == "Hurt0");
    CHECK(Listener.Take() == "out:Idle in:InAir in:Hurt start:Hurt ");
    CHECK(LAnimatorsLibrary::SetFlag(Hero, "Air", false));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::GetStates(Hero) == TArray<FString>{"Idle"});
    CHECK(Listener.Take() == "out:Hurt out:InAir in:Idle start:Idle ");
    CHECK(LAnimatorsLibrary::SetFlag(Hero, "Air", true));
    CHECK(LAnimatorsLibrary::Go(Hero, "Land"));
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Land"));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::GetStates(Hero) == TArray<FString>{"InAir", "Land"});
    CHECK(MAnimationTest::GetPiece(Hero) == "Land0");
    CHECK_FALSE(LAnimatorsLibrary::Go(Hero, "Nowhere"));
}

TEST_CASE("Animation graph: it goes on where a save left it")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Attack", EValueKind::Trigger).Hold = 1.0f;
    const FEntity Hero = Test.Begin(Maker);
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 50.0f));
    CHECK(LAnimatorsLibrary::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.05f);
    Test.World->FixedUpdate(0.25f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk3");

    // Through a file, on another entity
    const FAnimatorSave Before = LAnimatorsLibrary::Save(Hero);
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FAnimatorSave>();
    const FString Text = LDataFilesLibrary::Write(Struct, &Before);
    FAnimatorSave Saved;
    REQUIRE(LDataFilesLibrary::Read(Struct, &Saved, Text, "Save").IsOk());
    const FEntity Other = Test.AddHero(FAssetId());
    Other.EditComponent<CAnimatorComponent>().Graph = Hero.GetComponent<CAnimatorComponent>().Graph;
    CHECK(LAnimatorsLibrary::Restore(Other, Saved));
    CHECK(LAnimatorsLibrary::IsIn(Other, "Walk"));
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Other);
    Test.World->FixedUpdate(0.05f);
    CHECK(Listener.Take() == "");
    CHECK(MAnimationTest::GetPiece(Other) == "Walk3");
    CHECK(LAnimatorsLibrary::GetNow(Other).Time == doctest::Approx(LAnimatorsLibrary::GetNow(Hero).Time));
    CHECK(LDataFilesLibrary::Write(Struct, &Before) != FString());
    const FAnimatorSave First = LAnimatorsLibrary::Save(Hero);
    const FAnimatorSave Second = LAnimatorsLibrary::Save(Other);
    CHECK(LDataFilesLibrary::Write(Struct, &First) == LDataFilesLibrary::Write(Struct, &Second));
}
