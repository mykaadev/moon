#include "Flows/Libraries/LFlowsViewsLibrary.h"
#include "Flows/Types/FFlowSettings.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MFlowTest.h"

/** The messages about Flow, each in a line */
static FString FindProblems(const FFlow& Flow)
{
    TArray<FGraphProblem> Problems;
    Flow.Check(Problems);
    FString Text;
    for (const FGraphProblem& Problem : Problems)
    {
        Text += FString::Format("{}: {}\n", Problem.Part, Problem.Message);
    }
    return Text;
}

TEST_CASE("Flows: steps run one after the other, and a delay takes its time")
{
    MFlowMaker Maker;
    Maker.Add<FFlowDelayStep>("wait", "start").Seconds = 0.24f;
    Maker.Add<FFlowSendStep>("send", "wait").Signal = "Go";
    Maker.Add<FFlowEndStep>("end", "send").Name = "Won";
    CHECK(FindProblems(Maker.Flow) == "");
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step();
    CHECK(Test.Listener->Take() == "start wait ");
    Test.Step();
    CHECK(Test.GetFlows().Explain(Id, "wait") == "0.1 s left");
    Test.Step();
    CHECK(Test.Listener->Take() == "");
    Test.Step();
    CHECK(Test.Listener->Take() == "send !Go end end:Won ");

    // It stays for one more step of time
    REQUIRE(Test.GetFlows().Find(Id) != nullptr);
    CHECK(Test.GetFlows().Find(Id)->GetEnding() == "Won");
    Test.Step();
    CHECK(Test.GetFlows().Find(Id) == nullptr);
}

TEST_CASE("Flows: a step does an action with the value of a link, and the flow goes on at once")
{
    MFlowMaker Maker;
    Maker.Value("Shown", EValueKind::Flag, "false");
    FSwitchAction Switch;
    Switch.Who = "Lamp";
    Maker.Add<FFlowDoStep>("lamp", "start").Action = Switch;
    Maker.Add<FFlowGetValueStep>("shown").Name = "Shown";
    Maker.Link("shown", "Number", "lamp", "bOn");
    Maker.Add<FFlowEndStep>("end", "lamp");
    MFlowTest Test;
    const FAssetId Flow = Test.Add(Maker);
    Test.Begin();
    const FEntity Lamp = Test.World->CreateEntity("Lamp");
    (void)Test.Play(Flow);
    Test.Step();
    CHECK(Test.Listener->Take() == "start lamp end end: ");
    CHECK(!Lamp.IsActive());
}

TEST_CASE("Flows: lines run side by side and join again")
{
    MFlowMaker Maker;
    Maker.Add<FFlowSideBySideStep>("both", "start");
    Maker.Add<FFlowDelayStep>("short", "both", "1").Seconds = 0.1f;
    Maker.Add<FFlowDelayStep>("long", "both", "2").Seconds = 0.3f;
    Maker.Add<FFlowWaitForAllStep>("join", "short");
    Maker.Link("long", "Exit", "join");
    Maker.Add<FFlowEndStep>("end", "join");
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step(0.1f, 2);
    CHECK(Test.Listener->Take() == "start both short long join ");
    CHECK(Test.GetFlows().Explain(Id, "join") == "1 of 2 came");
    Test.Step(0.1f, 2);
    CHECK(Test.Listener->Take() == "end end: ");
}

TEST_CASE("Flows: a circle without a wait stops instead of the game")
{
    MFlowMaker Maker;
    Maker.Add<FFlowLogStep>("a", "start");
    Maker.Add<FFlowLogStep>("b", "a");
    Maker.Link("b", "Exit", "a");
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step();
    CHECK(Test.GetFlows().Find(Id)->IsOver());
}

TEST_CASE("Flows: a skip leaves the world as if every step had run")
{
    MFlowMaker Maker;
    Maker.Add<FFlowDelayStep>("wait", "start").Seconds = 60.0f;
    FFlowMoveStep& Move = Maker.Add<FFlowMoveStep>("move", "wait");
    Move.Way = FVector(0.0f, 0.0f, 300.0f);
    Move.Seconds = 30.0f;
    Maker.Add<FAskStep>("ask", "move");
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step();
    CHECK(Test.GetFlows().Skip(Id));
    CHECK(Test.Listener->Take() == "start wait move ask ");
    CHECK(Test.Hero.GetComponent<CTransformComponent>().Local.Location.Z == doctest::Approx(300.0f));
}

TEST_CASE("Flows: a save goes on where the flow was, with what it did before")
{
    MFlowMaker Maker;
    Maker.Value("Coins", EValueKind::Number, "");
    FFlowSetValueStep& Take = Maker.Add<FFlowSetValueStep>("take", "start");
    Take.Name = "Coins";
    Take.To = "7";
    FFlowMoveStep& Move = Maker.Add<FFlowMoveStep>("move", "take");
    Move.Way = FVector(50.0f, 0.0f, 0.0f);
    Move.Seconds = 0.0f;
    Maker.Add<FFlowDelayStep>("wait", "move").Seconds = 1.0f;
    MFlowMaker Short;
    Short.Add<FFlowEndStep>("end", "start").Name = "Done";
    MFlowTest Test;
    const FAssetId Flow = Test.Add(Maker);
    const FAssetId Other = Test.Add(Short);
    Test.Begin();
    (void)Test.Play(Flow, "Quest");
    (void)Test.Play(Other, "Intro");
    (void)Test.Play(Flow);
    Test.Step(0.25f, 3);
    const TArray<FFlowState> States = Test.GetFlows().Save();
    REQUIRE(States.Num() == 2);

    // Another world, as after a load
    Test.World.Reset();
    Test.Begin();
    Test.GetFlows().Restore(States);
    const int32 Quest = Test.Play(Flow, "Quest");
    const int32 Intro = Test.Play(Other, "Intro");
    CHECK(Test.GetFlows().Find(Intro)->IsOver());
    CHECK(Test.GetFlows().Find(Intro)->GetEnding() == "Done");
    CHECK(Test.GetFlows().Find(Quest)->FindValue("Coins")->ToText() == "7");
    CHECK(Test.Hero.GetComponent<CTransformComponent>().Local.Location.X == doctest::Approx(50.0f));
    Test.Step(0.25f);
    CHECK_FALSE(Test.GetFlows().Find(Quest)->IsOver());
    Test.Step(0.25f);
    CHECK(Test.GetFlows().Find(Quest)->IsOver());
    CHECK(Test.Listener->Take() == "end:Done end: ");
}

TEST_CASE("Flows: the flows of a scene start with it, side by side, and one ends with its entity")
{
    MFlowMaker Maker;
    Maker.Add<FFlowDelayStep>("wait", "start").Seconds = 10.0f;
    MFlowTest Test;
    const FAssetId Flow = Test.Add(Maker);
    Test.Begin();
    FEntity Settings = Test.World->CreateEntity("World Settings");
    Settings.AddComponent<CSceneSettingsComponent>();
    FEntity Door = Test.World->CreateEntity("Door");
    Door.SetId(FEntityId::New());
    Test.Hero.SetId(FEntityId::New());
    FFlowSettings& Start = Settings.AddComponent<FFlowSettings>();
    for (const FEntity About : {Test.Hero, Door})
    {
        FSceneFlow& Added = Start.Flows.Emplace();
        Added.Flow = Flow;
        Added.Entity = FEntityRef::To(About);
    }
    Test.Step();
    const TArray<MFlowRun*> Runs = Test.GetFlows().GetRuns();
    REQUIRE(Runs.Num() == 2);
    CHECK(Runs[0]->GetEntity() == Test.Hero);
    CHECK(Runs[1]->GetEntity() == Door);
    Door.Destroy();
    Test.Step(0.1f, 3);
    REQUIRE(Test.GetFlows().GetRuns().Num() == 1);
    CHECK(Test.GetFlows().GetRuns()[0]->GetEntity() == Test.Hero);
}

TEST_CASE("Flows: a jump leaves the world as the steps before would")
{
    MFlowMaker Maker;
    Maker.Value("Coins", EValueKind::Number, "2");
    FFlowSetValueStep& More = Maker.Add<FFlowSetValueStep>("more", "start");
    More.Name = "Coins";
    More.Change = EFlowChange::Add;
    More.To = "5";
    Maker.Add<FFlowSideBySideStep>("both", "more");
    FFlowMoveStep& Up = Maker.Add<FFlowMoveStep>("up", "both", "1");
    Up.Way = FVector(0.0f, 0.0f, 200.0f);
    Up.Seconds = 60.0f;
    FFlowMoveStep& Aside = Maker.Add<FFlowMoveStep>("aside", "both", "2");
    Aside.Way = FVector(30.0f, 0.0f, 0.0f);
    Aside.Seconds = 60.0f;
    Maker.Add<FFlowWaitForAllStep>("join", "up");
    Maker.Link("aside", "Exit", "join");
    Maker.Add<FFlowDelayStep>("rest", "join").Seconds = 60.0f;
    Maker.Add<FFlowDelayStep>("alone").Seconds = 1.0f;
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step();
    (void)Test.Listener->Take();
    REQUIRE(Test.GetFlows().Jump(Id, "rest"));
    CHECK(Test.Listener->Take() == "rest ");

    // The flow added the coins once before the jump, which does not count
    const MFlowRun& Run = *Test.GetFlows().Find(Id);
    CHECK(Run.FindValue("Coins")->ToText() == "7");
    CHECK(Run.GetEntity().ComputeWorldTransform().Location.Z == doctest::Approx(200.0f).epsilon(0.01));
    CHECK(Run.GetEntity().ComputeWorldTransform().Location.X == doctest::Approx(30.0f).epsilon(0.05));

    // Nothing leads to a node without links, so the run stays where it is
    CHECK(!Test.GetFlows().Jump(Id, "alone"));
    Test.Step();
    CHECK(!Test.GetFlows().Find(Id)->IsOver());
}
