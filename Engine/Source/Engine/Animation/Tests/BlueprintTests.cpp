#include "Blueprints/Data/FAnimatorSave.h"
#include "Blueprints/Library/FAnimationPrograms.h"
#include "Blueprints/Library/FBlueprintStates.h"
#include "MAnimationTest.h"
#include "World/FScenePlane.h"

/** A machine with the states Idle and Walk, joined by the number Speed, in that order */
static MBlueprintMaker MakeMoves()
{
    MBlueprintMaker Maker;
    Maker.Value("Speed", EValueKind::Number);
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    Maker.State("Walk", "Moves");
    (void)Maker.Arrow("MovesEntry", "Idle");
    (void)Maker.ArrowIf("Idle", "Walk", "Speed", EComparison::More, "10");
    (void)Maker.ArrowIf("Walk", "Idle", "Speed", EComparison::AtMost, "10");
    return Maker;
}

/** The messages about Blueprint, each in a line */
static FString FindProblems(const FAnimationBlueprint& Blueprint)
{
    TArray<FGraphProblem> Problems;
    Blueprint.Check(Problems);
    FString Text;
    for (const FGraphProblem& Problem : Problems)
    {
        Text += FString::Format("{}: {}\n", Problem.Part, Problem.Message);
    }
    return Text;
}

TEST_CASE("Animation blueprint: values take a machine from state to state")
{
    MAnimationTest Test;
    const MBlueprintMaker Maker = MakeMoves();
    CHECK(FindProblems(Maker.Blueprint) == "");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK(Listener.Take() == "in:Idle start:Idle ");
    CHECK(FAnimators::IsIn(Hero, "Idle"));
    Test.World->FixedUpdate(0.1f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle1");

    // The step in which the rule holds moves the new state on already
    CHECK(FAnimators::SetNumber(Hero, "Speed", 50.0f));
    CHECK_FALSE(FAnimators::SetNumber(Hero, "Sped", 50.0f));
    CHECK_FALSE(FAnimators::SetFlag(Hero, "Speed", true));
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk1");
    CHECK(Listener.Take() == "out:Idle in:Walk start:Walk ");
    CHECK(FAnimators::GetStates(Hero) == TArray<FString>{"Walk"});
    CHECK(FAnimators::GetNow(Hero).Time == doctest::Approx(0.15f));

    // What it waits for, in words
    CHECK(FAnimators::Explain(Hero) == TArray<FString>{"Walk \xE2\x86\x92 Idle waits for Speed \xE2\x89\xA4 10 (50 now)"});

    // For tools: where that arrow leads to, and the one that led here
    const FBlueprintStateComponent& State = Hero.GetComponent<FBlueprintStateComponent>();
    const TArray<FBlueprintWay> Ways = FBlueprintStates::FindWays(State, Hero);
    REQUIRE(Ways.Num() == 1);
    REQUIRE(Ways[0].To != IndexNone);
    CHECK(State.Program->Nodes[Ways[0].To].Name == "Idle");
    const FAnimationMemory* const Machine = State.Memories.FindByPredicate([](const FAnimationMemory& Each) { return Each.Arrow != IndexNone; });
    REQUIRE(Machine != nullptr);
    CHECK(State.Program->Nodes[State.Program->Arrows[Machine->Arrow].To].Name == "Walk");

    // Each state starts anew
    CHECK(FAnimators::SetValue(Hero, "Speed", "0").IsOk());
    CHECK(FAnimators::SetValue(Hero, "Speed", "fast").IsError());
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
}

TEST_CASE("Animation blueprint: a state is left exactly at its end")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Attack", EValueKind::Trigger);
    Maker.State("Attack", "Moves");
    (void)Maker.ArrowIf("Idle", "Attack", "Attack");
    (void)Maker.ArrowAtEnd("Attack", "Idle");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(MAnimationTest::GetPiece(Hero) == "Attack0");

    // 0.15 s are left of it, and the rest of the step is already of the next state
    Test.World->FixedUpdate(0.18f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK(FAnimators::GetNow(Hero).Time == doctest::Approx(0.03f));
    CHECK(Listener.Take() == "out:Attack in:Idle start:Idle done:Attack ");

    // The trigger was used, so nothing attacks again
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::IsIn(Hero, "Idle"));
}

TEST_CASE("Animation blueprint: a round of a sequence that loops ends too, without another one")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.State("Hurt", "Moves");
    (void)Maker.ArrowAtEnd("Idle", "Hurt");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.15f);
    (void)Listener.Take();
    Test.World->FixedUpdate(0.1f);
    CHECK(Listener.Take() == "out:Idle in:Hurt start:Hurt ");
}

TEST_CASE("Animation blueprint: one that plays nothing yet stands in the first picture of its set")
{
    MAnimationTest Test;
    MBlueprintMaker Maker;
    Maker.Machine("Moves");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    FSpriteComponent Shown;
    CHECK(FAnimators::ShowAt(Hero, 0.15f, Test.GetSession(), Shown));
    CHECK(Shown.Piece == "Idle0");
    Test.World->FixedUpdate(0.15f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
    CHECK(FAnimators::GetNow(Hero).Sequence.IsEmpty());
    CHECK(Listener.Take() == "");
}

TEST_CASE("Animation blueprint: a character of a world that does not play shows how it starts")
{
    MAnimationTest Test;
    const MBlueprintMaker Maker = MakeMoves();
    const MEntity Hero = Test.Begin(Maker);
    const TUniquePtr<MWorld> Edited = MWorld::Create();
    const MEntity Drawn = Edited->CreateEntity("Drawn");
    Drawn.AddComponent<FAnimatorComponent>(Hero.GetComponent<FAnimatorComponent>());
    FSpriteComponent Shown;
    CHECK(FAnimators::ShowAt(Drawn, 0.15f, Test.GetSession(), Shown));
    CHECK(Shown.Piece == "Idle1");
}

TEST_CASE("Animation blueprint: its values follow in a game also when a picture asked for it first")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Piece", EValueKind::Text).From = "Sprite.Piece";
    const FAssetId Id = Test.Begin(Maker).GetComponent<FAnimatorComponent>().Blueprint;
    MAnimationBlueprints& Blueprints = Test.GetSession().GetSubsystem<MAnimationBlueprints>();
    const MComponentRegistry Types;
    const TSharedPtr<const FAnimationProgram> Drawn = Blueprints.Find(Id, nullptr);
    const TSharedPtr<const FAnimationProgram> Played = Blueprints.Find(Id, &Types);
    REQUIRE(Drawn.IsValid());
    REQUIRE(Played.IsValid());
    const auto Follows = [](const FAnimationProgram& Program) { return !Program.Followed.IsEmpty() && Program.Followed[Program.Followed.Num() - 1].IsSet(); };
    CHECK_FALSE(Follows(*Drawn));
    CHECK(Follows(*Played));
    CHECK(Blueprints.Find(Id, nullptr) == Played);
}

TEST_CASE("Animation blueprint: a trigger waits as long as it says")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Attack", EValueKind::Trigger).Hold = 0.25f;
    Maker.State("Attack", "Moves");
    (void)Maker.ArrowIf("Walk", "Attack", "Attack");
    const MEntity Hero = Test.Begin(Maker);
    Test.World->FixedUpdate(0.1f);

    // Idle has no way to attack, so the trigger waits for Walk
    CHECK(FAnimators::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.1f);
    CHECK(FAnimators::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.1f);
    CHECK(FAnimators::IsIn(Hero, "Attack"));

    // For longer than it waits
    CHECK(FAnimators::Go(Hero, "Idle"));
    CHECK(FAnimators::SetNumber(Hero, "Speed", 0.0f));
    CHECK(FAnimators::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.2f);
    Test.World->FixedUpdate(0.2f);
    CHECK(FAnimators::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.1f);
    CHECK(FAnimators::IsIn(Hero, "Walk"));
}

TEST_CASE("Animation blueprint: Any State enters a state once while its rule holds")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Hurt", EValueKind::Flag);
    Maker.Value("Again", EValueKind::Trigger);
    Maker.Add<FAnyStateNode>("Any", "Moves");
    Maker.State("Hurt", "Moves");
    (void)Maker.ArrowIf("Any", "Hurt", "Hurt");
    Maker.ArrowIf("Any", "Hurt", "Again").bMayRestart = true;
    CHECK(FindProblems(Maker.Blueprint) == "");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::SetFlag(Hero, "Hurt", true));
    Test.World->FixedUpdate(0.05f);
    Test.World->FixedUpdate(0.05f);
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::GetNow(Hero).Time == doctest::Approx(0.15f));
    (void)Listener.Take();

    // Only the arrow that may start it again leads to where it is
    CHECK(FAnimators::Explain(Hero) == TArray<FString>{"Hurt \xE2\x86\x92 Hurt waits for Again (false now)"});
    CHECK(FAnimators::Fire(Hero, "Again"));
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::GetNow(Hero).Time == doctest::Approx(0.05f));
    CHECK(Listener.Take() == "out:Hurt in:Hurt start:Hurt ");
}

TEST_CASE("Animation blueprint: the arrow with the highest priority is taken, and a machine passes several states in a step")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.State("Hurt", "Moves");
    Maker.State("Land", "Moves");
    (void)Maker.ArrowIf("Idle", "Hurt", "Speed", EComparison::More, "20");
    Maker.ArrowIf("Idle", "Land", "Speed", EComparison::More, "20").Priority = 1;
    (void)Maker.ArrowIf("Land", "Walk", "Speed", EComparison::More, "30");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(FAnimators::SetNumber(Hero, "Speed", 25.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(Listener.Take() == "out:Idle in:Land start:Land ");
    CHECK(FAnimators::Go(Hero, "Idle"));
    CHECK(FAnimators::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(Listener.Take() == "out:Land in:Idle out:Idle in:Land out:Land in:Walk start:Walk ");
}

TEST_CASE("Animation blueprint: a conduit counts only when a way leads on from it")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Hit", EValueKind::Trigger);
    Maker.Value("Hard", EValueKind::Flag);
    MBlueprintMaker::AddRule(Maker.Add<FConduitNode>("Gate", "Moves").Rules, "Hit");
    Maker.State("Hurt", "Moves");
    (void)Maker.Arrow("Idle", "Gate");
    (void)Maker.ArrowIf("Gate", "Hurt", "Hard");
    CHECK(FindProblems(Maker.Blueprint) == "");
    const MEntity Hero = Test.Begin(Maker);
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::Fire(Hero, "Hit"));
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::IsIn(Hero, "Idle"));

    // The trigger was not used up by the way that led nowhere
    CHECK(FAnimators::SetFlag(Hero, "Hard", true));
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::IsIn(Hero, "Hurt"));
}

TEST_CASE("Animation blueprint: a sequence can play between two states, and be cut short")
{
    MAnimationTest Test;
    MBlueprintMaker Maker;
    Maker.Value("Speed", EValueKind::Number);
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    Maker.State("Walk", "Moves");
    (void)Maker.Arrow("MovesEntry", "Idle");
    Maker.ArrowIf("Idle", "Walk", "Speed", EComparison::More, "10").Between = "Land";
    (void)Maker.ArrowIf("Walk", "Idle", "Speed", EComparison::AtMost, "10");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(FAnimators::SetNumber(Hero, "Speed", 50.0f));
    Test.World->FixedUpdate(0.06f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Land0");
    CHECK(FAnimators::IsIn(Hero, "Walk"));
    CHECK(Listener.Take() == "out:Idle in:Walk start:Land ");
    Test.World->FixedUpdate(0.06f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk0");
    CHECK(FAnimators::GetNow(Hero).Time == doctest::Approx(0.02f));
    CHECK(Listener.Take() == "start:Walk done:Land ");

    // Cut short in the middle
    CHECK(FAnimators::Go(Hero, "Idle"));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Land0");
    CHECK(FAnimators::SetNumber(Hero, "Speed", 0.0f));
    Test.World->FixedUpdate(0.04f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Idle0");
}

TEST_CASE("Animation blueprint: a state can hold a machine, and code can go into it")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Air", EValueKind::Flag);
    Maker.Add<FStateNode>("InAir", "Moves").Name = "InAir";
    Maker.Machine("Flight", "InAir");
    Maker.State("Hurt", "Flight");
    Maker.State("Land", "Flight");
    (void)Maker.Arrow("FlightEntry", "Hurt");
    (void)Maker.ArrowIf("Hurt", "Land", "Speed", EComparison::More, "10");
    (void)Maker.ArrowIf("Idle", "InAir", "Air");
    (void)Maker.ArrowIf("InAir", "Idle", "Air", EComparison::Equal, "false");
    CHECK(FindProblems(Maker.Blueprint) == "");
    const MEntity Hero = Test.Begin(Maker);
    MAnimationListener& Listener = MAnimationTest::Listen(Hero);
    Test.World->FixedUpdate(0.05f);
    (void)Listener.Take();
    CHECK(FAnimators::SetFlag(Hero, "Air", true));
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::GetStates(Hero) == TArray<FString>{"InAir", "Hurt"});
    CHECK(MAnimationTest::GetPiece(Hero) == "Hurt0");
    CHECK(Listener.Take() == "out:Idle in:InAir in:Hurt start:Hurt ");
    CHECK(FAnimators::SetFlag(Hero, "Air", false));
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::GetStates(Hero) == TArray<FString>{"Idle"});
    CHECK(Listener.Take() == "out:Hurt out:InAir in:Idle start:Idle ");
    CHECK(FAnimators::SetFlag(Hero, "Air", true));
    CHECK(FAnimators::Go(Hero, "Land"));
    CHECK(FAnimators::IsIn(Hero, "Land"));
    Test.World->FixedUpdate(0.05f);
    CHECK(FAnimators::GetStates(Hero) == TArray<FString>{"InAir", "Land"});
    CHECK(MAnimationTest::GetPiece(Hero) == "Land0");
    CHECK_FALSE(FAnimators::Go(Hero, "Nowhere"));
}

TEST_CASE("Animation blueprint: the speed follows a value, and the direction stays where the last one pointed")
{
    MAnimationTest Test;
    MBlueprintMaker Maker;
    Maker.Value("Rate", EValueKind::Number, "2");
    Maker.Value("Way", EValueKind::Direction);
    Maker.Add<FPlayNode>("Play").Sequence = "Walk";
    Maker.Blueprint.Nodes[0].Value.Find<FPlayNode>()->SpeedValue = "Rate";
    Maker.Add<FSetDirectionNode>("Turn").Direction = "Way";
    Maker.Add<FResultNode>("Result");
    Maker.Wire("Play", "Turn");
    Maker.Wire("Turn", "Result");
    CHECK(FindProblems(Maker.Blueprint) == "");
    FAnimationSet Set;
    FAnimationSequence Walk = MAnimationTest::MakeSequence("Walk", Test.AddFlipbook("Right", 4));
    Walk.Directions = 2;
    FSequencePicture& Left = Walk.Pictures.Emplace();
    Left.Direction = 1;
    Left.Flipbook = Test.AddFlipbook("Left", 4);
    Set.Sequences.Add(Walk);
    Maker.Blueprint.Set = Test.AddSet("Turns", Set);
    const FAssetId Blueprint = Test.AddBlueprint("Turning", Maker.Blueprint);
    const MEntity Hero = Test.Begin(FAssetId());
    Hero.EditComponent<FAnimatorComponent>().Blueprint = Blueprint;
    Test.World->FixedUpdate(0.06f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Right1");
    CHECK(FAnimators::SetDirection(Hero, "Way", FVector2(-1.0f, 0.0f)));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left2");
    CHECK(FAnimators::SetDirection(Hero, "Way", FVector2()));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left3");
    CHECK(FAnimators::SetNumber(Hero, "Rate", 0.0f));
    Test.World->FixedUpdate(0.05f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Left3");
}

TEST_CASE("Animation blueprint: values follow the properties of an entity and of what it is a part of")
{
    const MComponentRegistry Types;
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    const MEntity Body = World->CreateEntity("Body");
    Body.FindOrAddComponent<FTransformComponent>().Local.Location = FVector(3.0f, 4.0f, 0.0f);
    const MEntity Picture = World->CreateEntity("Picture");
    Picture.SetParent(Body);
    Picture.AddComponent<FSpriteComponent>().Piece = "Open";
    MBlueprintMaker Maker;
    Maker.Value("Away", EValueKind::Number).From = "Transform.Local.Location";
    Maker.Value("Way", EValueKind::Direction).From = "Transform.Local.Location";
    Maker.Value("Up", EValueKind::Number).From = "Transform.Local.Location.Y";
    Maker.Value("Piece", EValueKind::Text).From = "Sprite.Piece";
    Maker.Value("Seen", EValueKind::Flag).From = "Sprite.bVisible";
    FBlueprintStateComponent State;
    FBlueprintStates::Begin(State, FAnimationPrograms::Make(Maker.Blueprint, &Types));

    // The picture has a place of its own only when it has a Transform
    Picture.RemoveComponent<FTransformComponent>();
    FBlueprintStates::BeginStep(State, Picture);
    const FNamedValue* const Values = State.Values.GetData() + FBlueprintStateComponent::FirstValue;
    CHECK(Values[0].Number.X == doctest::Approx(5.0f));
    CHECK(Values[1].Number == FScenePlane::Of(*World).ToPlane(FVector(3.0f, 4.0f, 0.0f)));
    CHECK(Values[2].Number.X == 4.0f);
    CHECK(Values[3].Text == "Open");
    CHECK(Values[4].IsOn());
}

TEST_CASE("Animation blueprint: it goes on where a save left it")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Attack", EValueKind::Trigger).Hold = 1.0f;
    const MEntity Hero = Test.Begin(Maker);
    CHECK(FAnimators::SetNumber(Hero, "Speed", 50.0f));
    CHECK(FAnimators::Fire(Hero, "Attack"));
    Test.World->FixedUpdate(0.05f);
    Test.World->FixedUpdate(0.25f);
    CHECK(MAnimationTest::GetPiece(Hero) == "Walk3");

    // Through a file, on another entity
    const FAnimatorSave Before = FAnimators::Save(Hero);
    const FStructInfo& Struct = FReflection::GetStruct<FAnimatorSave>();
    const FString Text = FDataFiles::Write(Struct, &Before);
    FAnimatorSave Saved;
    REQUIRE(FDataFiles::Read(Struct, &Saved, Text, "Save").IsOk());
    const MEntity Other = Test.AddHero(FAssetId());
    Other.EditComponent<FAnimatorComponent>().Blueprint = Hero.GetComponent<FAnimatorComponent>().Blueprint;
    CHECK(FAnimators::Restore(Other, Saved));
    CHECK(FAnimators::IsIn(Other, "Walk"));
    MAnimationListener& Listener = MAnimationTest::Listen(Other);
    Test.World->FixedUpdate(0.05f);
    CHECK(Listener.Take() == "");
    CHECK(MAnimationTest::GetPiece(Other) == "Walk3");
    CHECK(FAnimators::GetNow(Other).Time == doctest::Approx(FAnimators::GetNow(Hero).Time));
    CHECK(FDataFiles::Write(Struct, &Before) != FString());
    const FAnimatorSave First = FAnimators::Save(Hero);
    const FAnimatorSave Second = FAnimators::Save(Other);
    CHECK(FDataFiles::Write(Struct, &First) == FDataFiles::Write(Struct, &Second));
}

TEST_CASE("Animation blueprint: problems say what is missing")
{
    MBlueprintMaker Maker;
    CHECK(FindProblems(Maker.Blueprint) == ": The blueprint has no Result, so it shows nothing\n");
    Maker = MakeMoves();
    Maker.State("Alone", "Moves");
    (void)Maker.Arrow("Idle", "Alone");
    (void)Maker.ArrowIf("Alone", "Idle", "Sped");
    Maker.Value("Speed", EValueKind::Flag);
    (void)Maker.ArrowIf("Alone", "Walk", "Speed");
    const FString Text = FindProblems(Maker.Blueprint);
    CHECK(Text.Contains("Speed is a number: compare it with one, not with 'true'"));
    CHECK(Text.Contains("Two values are called Speed"));
    CHECK(Text.Contains("The blueprint has no value called Sped"));
    CHECK(Text.Contains("The arrow to the state Alone is never taken"));
    Maker = MBlueprintMaker();
    Maker.Machine("Moves");
    Maker.State("Idle", "Moves");
    CHECK(FindProblems(Maker.Blueprint).Contains("MovesEntry: Nothing says where the state machine Moves starts"));
}

TEST_CASE("Animation blueprint: a new one has a machine to fill")
{
    const FAnimationBlueprint New = FAnimationBlueprint::MakeNew();
    CHECK(FindProblems(New) == "Entry: Nothing says where the state machine Moves starts: draw an arrow from its Entry to a state\n");
    CHECK(FAnimationBlueprint::CanAdd(FStateNode(), nullptr).IsError());
    CHECK(FAnimationBlueprint::CanAdd(FPlayNode(), nullptr).IsOk());
    const FStateMachineNode Machine;
    CHECK(FAnimationBlueprint::CanAdd(FStateNode(), &Machine).IsOk());
    CHECK(FAnimationBlueprint::CanAdd(FPlayNode(), &Machine).IsError());
    CHECK(FAnimationBlueprint::CanLink(FStateNode(), FEntryNode()).IsError());
}

TEST_CASE("Animation blueprint: many characters cost little")
{
    MAnimationTest Test;
    MBlueprintMaker Maker = MakeMoves();
    Maker.Value("Hurt", EValueKind::Flag);
    Maker.Add<FAnyStateNode>("Any", "Moves");
    Maker.State("Hurt", "Moves");
    (void)Maker.ArrowIf("Any", "Hurt", "Hurt");
    (void)Maker.ArrowAtEnd("Hurt", "Idle");
    const MEntity Hero = Test.Begin(Maker);
    const FAssetId Blueprint = Hero.GetComponent<FAnimatorComponent>().Blueprint;
    TArray<MEntity> Heroes = {Hero};
    while (Heroes.Num() < 1000)
    {
        Heroes.Add(Test.AddHero(FAssetId()));
        Heroes.Last().EditComponent<FAnimatorComponent>().Blueprint = Blueprint;
    }
    for (int32 Step = 0; Step < 120; ++Step)
    {
        for (int32 Index = 0; Index < Heroes.Num(); ++Index)
        {
            (void)FAnimators::SetNumber(Heroes[Index], "Speed", (Index + Step) % 40 < 20 ? 50.0f : 0.0f);
        }
        Test.World->FixedUpdate(1.0f / 60.0f);
    }

    // The same values take each one to the same place
    CHECK(MAnimationTest::GetPiece(Heroes[40]) == MAnimationTest::GetPiece(Heroes[80]));
    CHECK(FAnimators::GetNow(Heroes[40]).Time == FAnimators::GetNow(Heroes[80]).Time);
}

TEST_CASE("Animation blueprint: an arrow says when it is taken")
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
