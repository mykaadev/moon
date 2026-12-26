#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationGraphs/Libraries/LAnimationProgramsLibrary.h"
#include "Animation/AnimationGraphs/Types/FAnimatorSave.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MAnimationTest.h"
#include "World/Types/FScenePlane.h"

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

TEST_CASE("Animation graph: a state is left exactly at its end")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Attack", EValueKind::Trigger);
    Maker.State("Attack", "Moves");
    (void)Maker.ArrowIf("Idle", "Attack", "Attack");
    (void)Maker.ArrowAtEnd("Attack", "Idle");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack0");

    // 0.15 s are left of it, and the rest of the step is already of the next state
    Test.World->FixedUpdate(0.18f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(0.03f));
    CHECK(Listener.Take() == "out:Attack in:Idle start:Idle done:Attack ");

    // The trigger was used, so nothing attacks again
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Idle"));
}

TEST_CASE("Animation graph: a round of a sequence that loops ends too, without another one")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.State("Hurt", "Moves");
    (void)Maker.ArrowAtEnd("Idle", "Hurt");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.15f);
    (void)Listener.Take();
    Test.World->FixedUpdate(0.1f);
    CHECK(Listener.Take() == "out:Idle in:Hurt start:Hurt ");
}

TEST_CASE("Animation graph: one that plays nothing yet stands in the first picture of its set")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Machine("Moves");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    CSpriteComponent Shown;
    CHECK(LAnimatorsLibrary::ShowAt(Hero, 0.15f, Test.GetSession(), Shown));
    CHECK(Shown.Piece == "Idle0");
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK(LAnimatorsLibrary::GetNow(Hero).Sequence.IsEmpty());
    CHECK(Listener.Take() == "");
}

TEST_CASE("Animation graph: a character of a world that does not play shows how it starts")
{
    MAnimationTest Test;
    const MAnimationGraphMaker Maker = MakeMoves();
    const FEntity Hero = Test.Begin(Maker);
    const TUniquePtr<MWorld> Edited = MWorld::Create();
    const FEntity Drawn = Edited->CreateEntity("Drawn");
    Drawn.AddComponent<CAnimatorComponent>(Hero.GetComponent<CAnimatorComponent>());
    CSpriteComponent Shown;
    CHECK(LAnimatorsLibrary::ShowAt(Drawn, 0.15f, Test.GetSession(), Shown));
    CHECK(Shown.Piece == "Idle1");
}

TEST_CASE("Animation graph: its values follow in a game also when a picture asked for it first")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Piece", EValueKind::Text).From = "Sprite.Piece";
    const FAssetId Id = Test.Begin(Maker).GetComponent<CAnimatorComponent>().Graph;
    SAnimationGraphsSubsystem& Graphs = Test.GetSession().GetSubsystem<SAnimationGraphsSubsystem>();
    const MComponentRegistry Types;
    const TSharedPtr<const FAnimationProgram> Drawn = Graphs.Find(Id, nullptr);
    const TSharedPtr<const FAnimationProgram> Played = Graphs.Find(Id, &Types);
    REQUIRE(Drawn.IsValid());
    REQUIRE(Played.IsValid());
    const auto Follows = [](const FAnimationProgram& Program) { return !Program.Followed.IsEmpty() && Program.Followed[Program.Followed.Num() - 1].IsSet(); };
    CHECK_FALSE(Follows(*Drawn));
    CHECK(Follows(*Played));
    CHECK(Graphs.Find(Id, nullptr) == Played);
}

TEST_CASE("Animation graph: a trigger waits as long as it says")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Attack", EValueKind::Trigger).Hold = 0.25f;
    Maker.State("Attack", "Moves");
    (void)Maker.ArrowIf("Walk", "Attack", "Attack");
    const FEntity Hero = Test.Begin(Maker);
    Test.World->FixedUpdate(0.1f);

    // Idle has no way to attack, so the trigger waits for Walk
    CHECK(LAnimatorsLibrary::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.1f);
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.1f);
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Attack"));

    // For longer than it waits
    CHECK(LAnimatorsLibrary::Go(Hero, "Idle"));
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 0.0f));
    CHECK(LAnimatorsLibrary::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.2f);
    Test.World->FixedUpdate(0.2f);
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.1f);
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Walk"));
}

TEST_CASE("Animation graph: Any State enters a state once while its rule holds")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Hurt", EValueKind::Flag);
    Maker.Value("Again", EValueKind::Trigger);
    Maker.Add<FAnyStateNode>("Any", "Moves");
    Maker.State("Hurt", "Moves");
    (void)Maker.ArrowIf("Any", "Hurt", "Hurt");
    Maker.ArrowIf("Any", "Hurt", "Again").bMayRestart = true;
    CHECK(FindProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::SetFlag(Hero, "Hurt", true));
    Test.World->FixedUpdate(0.05f);
    Test.World->FixedUpdate(0.05f);
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(0.15f));
    (void)Listener.Take();

    // Only the arrow that may start it again leads to where it is
    CHECK(LAnimatorsLibrary::Explain(Hero) == TArray<FString>{"Hurt \xE2\x86\x92 Hurt waits for Again (false now)"});
    CHECK(LAnimatorsLibrary::Fire(Hero, "Again"));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::GetNow(Hero).Time == doctest::Approx(0.05f));
    CHECK(Listener.Take() == "out:Hurt in:Hurt start:Hurt ");
}

TEST_CASE("Animation graph: the arrow with the highest priority is taken, and a machine passes several states in a step")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.State("Hurt", "Moves");
    Maker.State("Land", "Moves");
    (void)Maker.ArrowIf("Idle", "Hurt", "Speed", EComparison::More, "20");
    Maker.ArrowIf("Idle", "Land", "Speed", EComparison::More, "20").Priority = 1;
    (void)Maker.ArrowIf("Land", "Walk", "Speed", EComparison::More, "30");
    const FEntity Hero = Test.Begin(Maker);
    BAnimationListenerBehavior& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 25.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(Listener.Take() == "out:Idle in:Land start:Land ");
    CHECK(LAnimatorsLibrary::Go(Hero, "Idle"));
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(Listener.Take() == "out:Land in:Idle out:Idle in:Land out:Land in:Walk start:Walk ");
}

TEST_CASE("Animation graph: a conduit counts only when a way leads on from it")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Hit", EValueKind::Trigger);
    Maker.Value("Hard", EValueKind::Flag);
    MAnimationGraphMaker::AddRule(Maker.Add<FConduitNode>("Gate", "Moves").Rules, "Hit");
    Maker.State("Hurt", "Moves");
    (void)Maker.Arrow("Idle", "Gate");
    (void)Maker.ArrowIf("Gate", "Hurt", "Hard");
    CHECK(FindProblems(Maker.Graph) == "");
    const FEntity Hero = Test.Begin(Maker);
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::Fire(Hero, "Hit"));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Idle"));

    // The trigger was not used up by the way that led nowhere
    CHECK(LAnimatorsLibrary::SetFlag(Hero, "Hard", true));
    Test.World->FixedUpdate(0.05f);
    CHECK(LAnimatorsLibrary::IsIn(Hero, "Hurt"));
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

TEST_CASE("Animation graph: the speed follows a value, and the direction stays where the last one pointed")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker;
    Maker.Value("Rate", EValueKind::Number, "2");
    Maker.Value("Way", EValueKind::Direction);
    Maker.Add<FPlayNode>("Play").Sequence = "Walk";
    Maker.Graph.Nodes[0].Value.Find<FPlayNode>()->SpeedValue = "Rate";
    Maker.Add<FSetDirectionNode>("Turn").Direction = "Way";
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Play", "Turn");
    Maker.Wire("Turn", "Result");
    CHECK(FindProblems(Maker.Graph) == "");
    FAnimationSet Set;
    FAnimationSequence Walk = MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Right", 4));
    Walk.Directions = 2;
    FSequencePicture& Left = Walk.Pictures.Emplace();
    Left.Direction = 1;
    Left.Flipbook = Test.AddFlipbook("Left", 4);
    Set.Sequences.Add(Walk);
    Maker.Graph.Set = Test.AddSet("Turns", Set);
    const FAssetId Graph = Test.AddGraph("Turning", Maker.Graph);
    const FEntity Hero = Test.Begin(FAssetId());
    Hero.EditComponent<CAnimatorComponent>().Graph = Graph;
    Test.World->FixedUpdate(0.06f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Right1");
    CHECK(LAnimatorsLibrary::SetDirection(Hero, "Way", FVector2(-1.0f, 0.0f)));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left2");
    CHECK(LAnimatorsLibrary::SetDirection(Hero, "Way", FVector2()));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left3");
    CHECK(LAnimatorsLibrary::SetNumber(Hero, "Rate", 0.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left3");
}

TEST_CASE("Animation graph: values follow the properties of an entity and of what it is a part of")
{
    const MComponentRegistry Types;
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    const FEntity Body = World->CreateEntity("Body");
    Body.FindOrAddComponent<CTransformComponent>().Local.Location = FVector(3.0f, 4.0f, 0.0f);
    const FEntity Picture = World->CreateEntity("Picture");
    Picture.SetParent(Body);
    Picture.AddComponent<CSpriteComponent>().Piece = "Open";
    MAnimationGraphMaker Maker;
    Maker.Value("Away", EValueKind::Number).From = "Transform.Local.Location";
    Maker.Value("Way", EValueKind::Direction).From = "Transform.Local.Location";
    Maker.Value("Up", EValueKind::Number).From = "Transform.Local.Location.Y";
    Maker.Value("Piece", EValueKind::Text).From = "Sprite.Piece";
    Maker.Value("Seen", EValueKind::Flag).From = "Sprite.bVisible";
    CAnimationGraphStateComponent State;
    LAnimationGraphStatesLibrary::Begin(State, LAnimationProgramsLibrary::Make(Maker.Graph, &Types));

    // The picture has a place of its own only when it has a Transform
    Picture.RemoveComponent<CTransformComponent>();
    LAnimationGraphStatesLibrary::BeginStep(State, Picture);
    const FNamedValue* const Values = State.Values.GetData() + CAnimationGraphStateComponent::FirstValue;
    CHECK(Values[0].Number.X == doctest::Approx(5.0f));
    CHECK(Values[1].Number == FScenePlane::Of(*World).ToPlane(FVector(3.0f, 4.0f, 0.0f)));
    CHECK(Values[2].Number.X == 4.0f);
    CHECK(Values[3].Text == "Open");
    CHECK(Values[4].IsOn());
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

TEST_CASE("Animation graph: problems say what is missing")
{
    MAnimationGraphMaker Maker;
    CHECK(FindProblems(Maker.Graph) == ": The graph has no Result, so it shows nothing\n");
    Maker = MakeMoves();
    Maker.State("Alone", "Moves");
    (void)Maker.Arrow("Idle", "Alone");
    (void)Maker.ArrowIf("Alone", "Idle", "Sped");
    Maker.Value("Speed", EValueKind::Flag);
    (void)Maker.ArrowIf("Alone", "Walk", "Speed");
    const FString Text = FindProblems(Maker.Graph);
    CHECK(Text.Contains("Speed is a number: compare it with one, not with 'true'"));
    CHECK(Text.Contains("Two values are called Speed"));
    CHECK(Text.Contains("The graph has no value called Sped"));
    CHECK(Text.Contains("The arrow to the state Alone is never taken"));
    Maker = MAnimationGraphMaker();
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    CHECK(FindProblems(Maker.Graph).Contains("MovesEntry: Nothing says where the state machine Moves starts"));
}

TEST_CASE("Animation graph: a new one has a machine to fill")
{
    const FAnimationGraph New = FAnimationGraph::MakeNew();
    CHECK(FindProblems(New) == "Entry: Nothing says where the state machine Moves starts: draw an arrow from its Entry to a state\n");
    CHECK(FAnimationGraph::CanAdd(FStateNode(), nullptr).IsError());
    CHECK(FAnimationGraph::CanAdd(FPlayNode(), nullptr).IsOk());
    const FStateMachineNode Machine;
    CHECK(FAnimationGraph::CanAdd(FStateNode(), &Machine).IsOk());
    CHECK(FAnimationGraph::CanAdd(FPlayNode(), &Machine).IsError());
    CHECK(FAnimationGraph::CanLink(FStateNode(), FEntryNode()).IsError());
}

TEST_CASE("Animation graph: many characters cost little")
{
    MAnimationTest Test;
    MAnimationGraphMaker Maker = MakeMoves();
    Maker.Value("Hurt", EValueKind::Flag);
    Maker.Add<FAnyStateNode>("Any", "Moves");
    Maker.State("Hurt", "Moves");
    (void)Maker.ArrowIf("Any", "Hurt", "Hurt");
    (void)Maker.ArrowAtEnd("Hurt", "Idle");
    const FEntity Hero = Test.Begin(Maker);
    const FAssetId Graph = Hero.GetComponent<CAnimatorComponent>().Graph;
    TArray<FEntity> Heroes = {Hero};
    while (Heroes.Num() < 1000)
    {
        Heroes.Add(Test.AddHero(FAssetId()));
        Heroes.Last().EditComponent<CAnimatorComponent>().Graph = Graph;
    }
    for (int32 Step = 0; Step < 120; ++Step)
    {
        for (int32 Index = 0; Index < Heroes.Num(); ++Index)
        {
            (void)LAnimatorsLibrary::SetNumber(Heroes[Index], "Speed", (Index + Step) % 40 < 20 ? 50.0f : 0.0f);
        }
        Test.World->FixedUpdate(1.0f / 60.0f);
    }

    // The same values take each one to the same place
    CHECK(MAnimationTest::GetPiece(Heroes[40]) == MAnimationTest::GetPiece(Heroes[80]));
    CHECK(LAnimatorsLibrary::GetNow(Heroes[40]).Time == LAnimatorsLibrary::GetNow(Heroes[80]).Time);
}

TEST_CASE("Animation graph: an arrow says when it is taken")
{
    FAnimationArrow Arrow;
    const auto GetLabel = [&Arrow]()
    {
        FGraphLinkDesc Desc;
        Arrow.Describe(Desc);
        return Desc.Label;
    };
    CHECK(GetLabel().IsEmpty());
    FValueCondition Fast;
    Fast.Name = "Speed";
    Fast.Is = EComparison::More;
    Fast.With = "5";
    Arrow.Rules.Emplace() = Fast;
    CHECK(GetLabel() == "Speed > 5");
    Arrow.bAtEnd = true;
    Arrow.Between = "Land";
    CHECK(GetLabel() == "Speed > 5, at the end, plays Land");
}
