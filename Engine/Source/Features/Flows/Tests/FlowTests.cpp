#include "Flows/Libraries/LFlowsViewsLibrary.h"
#include "Flows/Types/FFlowSettings.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "MFlowTest.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"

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

TEST_CASE("Flows: values, a circle of steps, and numbers that links bring")
{
    MFlowMaker Maker;
    Maker.Value("Coins", EValueKind::Number, "2");
    Maker.Add<FFlowRepeatStep>("round", "start").Times = 3;
    FFlowSetValueStep& More = Maker.Add<FFlowSetValueStep>("more", "round", "Again");
    More.Name = "Coins";
    More.Change = EFlowChange::Add;
    More.To = "100";
    Maker.Link("round", "Round", "more", "To");
    Maker.Link("more", "Exit", "round");
    Maker.Add<FFlowGetValueStep>("coins").Name = "Coins";
    FFlowCompareStep& Rich = Maker.Add<FFlowCompareStep>("rich", "round", "Done");
    Rich.Is = EComparison::Equal;
    Rich.With = "8";
    Maker.Link("coins", "Number", "rich", "Value");
    Maker.Add<FFlowEndStep>("yes", "rich", "Yes").Name = "Rich";
    Maker.Add<FFlowEndStep>("no", "rich", "No").Name = "Poor";
    CHECK(FindProblems(Maker.Flow) == "");
    MFlowTest Test;
    Test.Run(Maker);
    Test.Step();

    // 2 and the rounds 1, 2 and 3
    CHECK(Test.Listener->Take() == "start round more round more round more round rich yes end:Rich ");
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

TEST_CASE("Flows: conditions look at values, and a wait goes on in the step that they hold")
{
    MFlowMaker Maker;
    Maker.Value("Open", EValueKind::Flag, "");
    FValueCondition& Condition = Maker.Add<FFlowWaitUntilStep>("wait", "start").Conditions.Emplace().Set<FValueCondition>();
    Condition.Name = "Open";
    Condition.Is = EComparison::Equal;
    Condition.With = "true";
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step(0.1f, 3);
    MFlowRun* const Run = Test.GetFlows().Find(Id);
    CHECK_FALSE(Run->IsOver());
    CHECK(Run->SetValue("Open", "true").IsOk());
    CHECK_FALSE(Run->SetValue("Opened", "true").IsOk());
    Test.Step();
    CHECK(Run->IsOver());
}

TEST_CASE("Flows: properties of entities change at once and over time, and entities move")
{
    MFlowMaker Maker;
    FFlowSetPropertyStep& Lift = Maker.Add<FFlowSetPropertyStep>("lift", "start");
    Lift.Property = "Transform.Local.Location.Z";
    Lift.Change = EFlowChange::Add;
    Lift.To = "100";
    Lift.Seconds = 1.0f;
    FFlowMoveStep& Move = Maker.Add<FFlowMoveStep>("move", "lift");
    Move.Target = "Marker";
    Move.Way = FVector(0.0f, 10.0f, 0.0f);
    Move.Ease = EEase::Linear;
    FFlowSwitchStep& Hide = Maker.Add<FFlowSwitchStep>("hide", "move");
    Hide.Who = "Marker";
    Hide.bOn = false;
    MFlowTest Test;
    const FAssetId Flow = Test.Add(Maker);
    Test.Begin();
    const FEntity Marker = Test.World->CreateEntity("Marker");
    Marker.FindOrAddComponent<CTransformComponent>().Local.Location = FVector(200.0f, 0.0f, 0.0f);
    (void)Test.Play(Flow);
    const auto GetPlace = [&Test]() { return Test.Hero.GetComponent<CTransformComponent>().Local.Location; };
    Test.Step(0.25f, 3);
    CHECK(GetPlace().Z == doctest::Approx(50.0f));
    Test.Step(0.25f, 2);
    CHECK(GetPlace().Z == doctest::Approx(100.0f));
    Test.Step(0.25f, 2);
    CHECK(GetPlace().X == doctest::Approx(100.0f));
    CHECK(Marker.IsActive());
    Test.Step(0.25f, 2);
    CHECK(GetPlace().X == doctest::Approx(200.0f));
    CHECK(GetPlace().Y == doctest::Approx(10.0f));
    CHECK(GetPlace().Z == doctest::Approx(0.0f));
    CHECK_FALSE(Marker.IsActive());
}

TEST_CASE("Flows: writing a property keeps it in its range, and says what it cannot do")
{
    MFlowTest Test;
    Test.Begin();
    CHECK(LEntityPropertiesLibrary::WriteText(Test.Hero, "Transform.Local.Location.Y", "12.5").IsOk());
    CHECK(*LEntityPropertiesLibrary::ReadText(Test.Hero, "Transform.Local.Location.Y") == "12.5");
    CHECK(LEntityPropertiesLibrary::WriteText(Test.Hero, "Transform.Local.Location", "[1, 2, 3]").IsOk());
    CHECK(Test.Hero.GetComponent<CTransformComponent>().Local.Location == FVector(1.0f, 2.0f, 3.0f));
    CHECK_FALSE(LEntityPropertiesLibrary::WriteText(Test.Hero, "Transform.Local.Location.Y", "high").IsOk());
    CHECK_FALSE(LEntityPropertiesLibrary::WriteText(Test.Hero, "Transform.Nothing", "1").IsOk());
    CHECK_FALSE(LEntityPropertiesLibrary::WriteText(FEntity(), "Transform.Local.Location.Y", "1").IsOk());
}

TEST_CASE("Flows: a step waits for signals from now on, or also for earlier ones")
{
    MFlowMaker Maker;
    Maker.Add<FFlowDelayStep>("wait", "start").Seconds = 0.2f;
    FFlowWaitForSignalStep& Earlier = Maker.Add<FFlowWaitForSignalStep>("earlier", "wait");
    Earlier.Signal = "Bell";
    Earlier.bCountsEarlier = true;
    FFlowWaitForSignalStep& Later = Maker.Add<FFlowWaitForSignalStep>("later", "earlier");
    Later.Signal = "Bell";
    Later.Times = 2;
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step();
    Test.GetFlows().Send("Bell");
    Test.Step(0.1f, 3);
    CHECK(Test.GetFlows().Explain(Id, "later") == "Bell: 0 of 2");
    Test.GetFlows().Send("Bell");
    Test.Step();
    CHECK_FALSE(Test.GetFlows().Find(Id)->IsOver());
    Test.GetFlows().Send("Bell");
    Test.Step();
    CHECK(Test.GetFlows().Find(Id)->IsOver());
}

TEST_CASE("Flows: a project's own step waits for an answer, in its own type of flow")
{
    TFlowMaker<FTalk> Maker;
    Maker.Flow.Speaker = "Guard";
    Maker.Add<FAskStep>("ask", "start");
    Maker.Add<FFlowEndStep>("yes", "ask", "Agree").Name = "Friend";
    Maker.Add<FFlowEndStep>("no", "ask", "Refuse").Name = "Enemy";
    MFlowTest Test;
    const int32 Id = Test.Run(Maker);
    Test.Step(0.1f, 2);
    CHECK(Test.GetFlows().GetAnswers(Id, "ask").Num() == 2);

    // Nobody skips a question
    CHECK(Test.GetFlows().Skip(Id));
    CHECK_FALSE(Test.GetFlows().Find(Id)->IsOver());
    Test.GetFlows().Answer(Id, "ask", "Refuse");
    Test.Step();
    CHECK(Test.GetFlows().Find(Id)->GetEnding() == "Enemy");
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

TEST_CASE("Flows: a flow runs another one and goes on by its end")
{
    MFlowTest Test;
    MFlowMaker Inner;
    Inner.Add<FFlowDelayStep>("wait", "start").Seconds = 0.1f;
    Inner.Add<FFlowEndStep>("won", "wait").Name = "Won";
    MFlowMaker Outer;
    FFlowRunFlowStep& Run = Outer.Add<FFlowRunFlowStep>("run", "start");
    Run.Other = Test.Add(Inner);
    FFlowEnding& Won = Run.Endings.Emplace();
    Won.Id = "w";
    Won.Name = "Won";
    Outer.Add<FFlowEndStep>("good", "run", "w").Name = "Good";
    Outer.Add<FFlowEndStep>("other", "run").Name = "Other";
    const FAssetId Flow = Test.Add(Outer);
    Test.Begin();
    const int32 Id = Test.Play(Flow);
    Test.Step(0.1f, 6);
    CHECK(Test.GetFlows().Find(Id) == nullptr);
    CHECK(Test.Listener->Take() == "start run start wait won end:Won good end:Good ");
    CHECK(Test.GetFlows().GetRuns().IsEmpty());
}

TEST_CASE("Flows: one flow of a channel runs at a time")
{
    MFlowMaker Maker;
    Maker.Flow.Channel = "Talk";
    Maker.Add<FFlowDelayStep>("wait", "start").Seconds = 0.15f;
    MFlowTest Test;
    const FAssetId Flow = Test.Add(Maker);
    Test.Begin();
    (void)Test.Play(Flow);
    (void)Test.Play(Flow);
    Test.Step();
    CHECK(Test.Listener->Take() == "start wait ");
    Test.Step(0.1f, 3);
    CHECK(Test.Listener->Take() == "end: start wait ");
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

TEST_CASE("Flows: the check finds steps that never run and names that nothing has")
{
    MFlowMaker Maker;
    Maker.Add<FFlowSetValueStep>("set", "start").Name = "Coins";
    Maker.Add<FFlowDelayStep>("lost");
    CHECK(FindProblems(Maker.Flow) == "set: The flow has no value called Coins\nlost: Nothing leads here\n");
    MFlowMaker Empty;
    Empty.Flow.Nodes[0].Value.Set<FFlowGetValueStep>();
    CHECK(FindProblems(Empty.Flow) == ": Nothing runs without a Start\n");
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

TEST_CASE("Flows: a flow that runs itself stacks up, and the deepest one goes on when no more fit")
{
    // Its asset has to be there before it can name itself
    MFlowTest Test;
    MFlowMaker Maker;
    const FAssetId Flow = FAssetId::New();
    Maker.Add<FFlowRunFlowStep>("again", "start").Other = Flow;
    Maker.Add<FFlowEndStep>("end", "again").Name = "Out";
    Test.Add(Maker, Flow);
    Test.Begin();
    const int32 Id = Test.Play(Flow);
    Test.Step(0.1f, 10);
    const TArray<MFlowRun*> Runs = Test.GetFlows().GetRuns();
    REQUIRE(Runs.Num() > 3);
    CHECK(Test.GetFlows().GetDepth(*Runs[3]) == 3);
    CHECK(Runs[3]->GetPlay().Parent == Runs[2]->GetId());
    Test.Step(0.1f, SFlowsSubsystem::MostDepth * 4);
    CHECK(Test.GetFlows().Find(Id) == nullptr);
    CHECK(Test.GetFlows().GetRuns().IsEmpty());
}

TEST_CASE("Flows: the end of a flow ends those that it waits for")
{
    MFlowTest Test;
    MFlowMaker Inner;
    Inner.Add<FFlowDelayStep>("wait", "start").Seconds = 10.0f;
    MFlowMaker Outer;
    Outer.Add<FFlowRunFlowStep>("run", "start").Other = Test.Add(Inner);
    const FAssetId Flow = Test.Add(Outer);
    Test.Begin();
    const int32 Id = Test.Play(Flow);
    Test.Step(0.1f, 3);
    CHECK(Test.GetFlows().GetRuns().Num() == 2);
    Test.GetFlows().Stop(Id);
    Test.Step(0.1f, 4);
    CHECK(Test.GetFlows().GetRuns().IsEmpty());
}

TEST_CASE("Flows: the view of all flows shows each below the one that waits for it, and how far its steps are")
{
    MFlowTest Test;
    MFlowMaker Inner;
    Inner.Add<FFlowSendStep>("send", "start").Signal = "Go";
    Inner.Add<FFlowDelayStep>("wait", "send").Seconds = 1.0f;
    MFlowMaker Outer;
    Outer.Add<FFlowRunFlowStep>("run", "start").Other = Test.Add(Inner);
    MFlowMaker Other;
    Other.Add<FAskStep>("ask", "start");
    const FAssetId Flow = Test.Add(Outer);
    const FAssetId Asks = Test.Add(Other);
    Test.Begin();
    (void)Test.Play(Flow);
    (void)Test.Play(Asks);
    Test.Step(0.25f, 4);
    const FFlowsView View = LFlowsViewsLibrary::Make(Test.GetFlows());
    REQUIRE(View.Runs.Num() == 3);
    CHECK(View.Runs[0].About == "Hero");
    CHECK(View.Runs[0].Depth == 0);
    CHECK(View.Runs[1].Depth == 1);
    CHECK(View.Runs[2].Depth == 0);
    REQUIRE(View.Runs[1].Steps.Num() == 3);
    CHECK_FALSE(View.Runs[1].Steps[1].bActive);
    CHECK(View.Runs[1].Steps[2].Title == "Delay");
    CHECK(View.Runs[1].Steps[2].bActive);
    REQUIRE(View.Runs[1].Steps[2].Progress.IsSet());
    CHECK(*View.Runs[1].Steps[2].Progress > 0.0f);
    CHECK(*View.Runs[1].Steps[2].Progress < 1.0f);
    CHECK(View.Runs[2].Steps.Last().Title == "Ask");
    CHECK_FALSE(View.Runs[2].Steps.Last().Progress.IsSet());
}
