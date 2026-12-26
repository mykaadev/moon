#include "Authoring/Graphs/Libraries/LGraphFilesLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphLayoutLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphLevelsLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphTidyLibrary.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "GraphTestTypes.h"
#include "MAuthoringTestProject.h"
#include "World/Graphs/Libraries/LGraphKindsLibrary.h"

// The registries with the kind of the tests, for as long as it lives
struct FTestGraphKinds final
{
    FTestGraphKinds()
    {
        Registries.AddRegistry<MAssetTypeRegistry>();
        Registries.AddRegistry<MGraphKindRegistry>();
        LGraphKindsLibrary::Register<FTestFlow>(Registries);
        MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();
        Kinds.Register<FTestStep, FTestSayStep>("Say");
        Kinds.Register<FTestStep, FTestChoiceStep>("Choice");
        Kinds.Register<FTestStep, FTestNumberStep>("Number");
        Kinds.Register<FTestStep, FTestStateStep>("State");
        Kinds.Register<FTestStep, FTestWaitStep>("Wait");
        Kinds.Register<FTestStep, FTestQuietStep>("Quiet");
    }

    /** The kind */
    [[nodiscard]] const FGraphKindDesc& Get() const { return *Registries.GetRegistry<MGraphKindRegistry>().FindDesc("TestFlow"); }

    MRegistries Registries;
};

// A graph in memory
struct FTestGraph final
{
    /** Adds a node of Type with the id Id */
    void Add(FStringView Id, FStringView Type, FStringView Inside = "")
    {
        const TResult<FString> Made = Graph.AddNode(Type, FVector2(), Inside);
        REQUIRE(Made.IsOk());
        REQUIRE(Graph.SetId(*Made, Id).IsOk());
    }

    /** Links two nodes, wherever that works, and gives the link the id Id */
    void Link(FStringView Id, FStringView From, FStringView To)
    {
        const TResult<FString> Made = Graph.AddLinkAnywhere(From, "", To, "");
        REQUIRE(Made.IsOk());
        REQUIRE(Graph.SetId(*Made, Id).IsOk());
    }

    /** The message of the error of Result */
    template <typename ValueType>
    [[nodiscard]] static FString GetError(const TResult<ValueType>& Result)
    {
        return Result.IsError() ? Result.GetError().Message : FString();
    }

    FTestGraphKinds Kinds;

    FTestFlow Flow;

    MGraph Graph = MGraph(Kinds.Get(), &Flow);
};

TEST_CASE("Links join an output and an input of one type, and a pin for one link gives up its old one")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Add("n", "Number");
    Test.Add("d", "Choice");
    Test.Add("e", "Choice");

    CHECK(FTestGraph::GetError(Test.Graph.AddLink("a", "Then", "a", "In")).Contains("itself"));
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("a", "Next", "b", "In")).Contains("no output 'Next'"));
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("a", "In", "b", "In")).Contains("no output 'In'"));
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("n", "Value", "a", "In")).Contains("gives Float"));
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("a", "Then", "x", "In")).Contains("no node 'x'"));
    CHECK(Test.Flow.Links.IsEmpty());

    // One output leads to one step, and a step is reached from many
    REQUIRE(Test.Graph.AddLink("a", "Then", "b", "In").IsOk());
    REQUIRE(Test.Graph.AddLink("a", "Then", "c", "In").IsOk());
    REQUIRE(Test.Flow.Links.Num() == 1);
    CHECK(Test.Flow.Links[0].To == "c");
    REQUIRE(Test.Graph.AddLink("b", "Then", "c", "In").IsOk());
    CHECK(Test.Flow.Links.Num() == 2);
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("b", "Then", "c", "In")).Contains("already"));

    // A number goes to many, and an amount comes from one
    REQUIRE(Test.Graph.AddLinkAnywhere("n", "", "d", "").IsOk());
    REQUIRE(Test.Graph.AddLinkAnywhere("n", "", "e", "").IsOk());
    CHECK(Test.Flow.Links.Num() == 4);
    CHECK(Test.Flow.Links.Last().In == "Amount");
}

TEST_CASE("A link that names no pin takes one that is free before it takes the place of another")
{
    FTestGraph Test;
    Test.Add("choice", "Choice");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Add("d", "Say");
    TArray<FTestChoice>& Choices = Test.Flow.Nodes[0].Value.Find<FTestChoiceStep>()->Choices;
    Choices.SetNum(2);
    Choices[0].Id = "Yes";
    Choices[1].Id = "No";
    REQUIRE(Test.Graph.AddLinkAnywhere("choice", "", "b", "").IsOk());
    REQUIRE(Test.Graph.AddLinkAnywhere("choice", "", "c", "").IsOk());
    REQUIRE(Test.Flow.Links.Num() == 2);
    CHECK(Test.Flow.Links[0].Out == "Yes");
    CHECK(Test.Flow.Links[1].Out == "No");

    // Without a free one, the first gives up its link
    REQUIRE(Test.Graph.AddLinkAnywhere("choice", "", "d", "").IsOk());
    REQUIRE(Test.Flow.Links.Num() == 2);
    CHECK(Test.Flow.Links[1].To == "d");
    CHECK(Test.Flow.Links[1].Out == "Yes");
}

TEST_CASE("A node that runs has Execute and Exit, which join only each other")
{
    FTestGraph Test;
    Test.Add("a", "Wait");
    Test.Add("b", "Wait");
    Test.Add("c", "Wait");
    Test.Add("n", "Number");
    const FGraphNodeDesc Desc = Test.Graph.Describe(0);
    REQUIRE(Desc.Pins.Num() == 5);
    CHECK(Desc.FindPin("Execute", true)->bRuns);
    CHECK(Desc.FindPin("Execute", true)->bMany);
    CHECK(Desc.FindPin("Exit", false)->bRuns);
    CHECK_FALSE(Desc.FindPin("Exit", false)->bMany);
    CHECK_FALSE(Desc.FindPin("Seconds", true)->bRuns);
    CHECK_FALSE(Desc.FindPin("Seconds", true)->bMany);
    CHECK(Desc.FindPin("Waited", false)->bMany);

    CHECK(Test.Graph.CheckLink("a", "Exit", "b", "Execute").IsOk());
    CHECK(Test.Graph.CheckLink("a", "Exit", "b", "Seconds").IsError());
    CHECK(Test.Graph.CheckLink("n", "Value", "b", "Execute").IsError());
    CHECK(Test.Graph.CheckLink("n", "Value", "b", "Seconds").IsOk());
    CHECK(Test.Graph.CheckLink("a", "Waited", "b", "Seconds").IsOk());

    // The box says which pins run, so that the view can draw them apart
    const FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    CHECK(Picture.Nodes[0].Pins[0].bRuns);
    CHECK_FALSE(Picture.Nodes[0].Pins[2].bRuns);

    // One pin that runs on each side needs no name, and a value next to it does
    CHECK(Picture.Nodes[0].Pins[0].Label.IsEmpty());
    CHECK(Picture.Nodes[0].Pins[1].Label.IsEmpty());
    CHECK(Picture.Nodes[0].Pins[2].Label == "Seconds");
    CHECK(Picture.Nodes[0].Pins[3].Label == "Waited");
}

TEST_CASE("A node that opens starts with nodes in it, and takes only those that its kind lets in")
{
    FTestGraph Test;
    const TResult<FString> Quiet = Test.Graph.AddNode("Quiet", FVector2(5.0f, 5.0f));
    REQUIRE(Quiet.IsOk());
    REQUIRE(Test.Flow.Nodes.Num() == 3);
    CHECK(Test.Flow.Nodes[0].Id == *Quiet);
    CHECK(Test.Flow.Nodes[2].Inside == *Quiet);
    CHECK(Test.Flow.Nodes[2].Place == FVector2(300.0f, 0.0f));
    REQUIRE(Test.Flow.Links.Num() == 1);
    CHECK(Test.Flow.Links[0].To == Test.Flow.Nodes[2].Id);

    // From above, the link in it does not show
    const FGraphPicture Above = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    CHECK(Above.Nodes.Num() == 1);
    CHECK(Above.Links.IsEmpty());

    // A group in it changes nothing about what fits, and what does not fit leaves nothing behind
    const TResult<FString> Group = Test.Graph.AddGroup("Group", {Test.Flow.Nodes[2].Id});
    REQUIRE(Group.IsOk());
    CHECK(FTestGraph::GetError(Test.Graph.AddNode("Say", FVector2(), *Quiet)) == "It is quiet in there.");
    CHECK(FTestGraph::GetError(Test.Graph.AddNode("Say", FVector2(), *Group)) == "It is quiet in there.");
    CHECK(Test.Graph.AddNode("Number", FVector2(), *Group).IsOk());
    CHECK(Test.Flow.Nodes.Num() == 4);
    Test.Add("loud", "Say");
    const FString Copy = Test.Graph.Copy({"loud"});
    CHECK(FTestGraph::GetError(Test.Graph.Paste(Copy, FVector2(), *Quiet)) == "It is quiet in there.");
    CHECK(Test.Flow.Nodes.Num() == 5);
    CHECK(Test.Graph.Paste(Copy, FVector2()).IsOk());

    // A copy of the whole brings what lies in it, and no second start
    const FString Whole = Test.Graph.Copy({*Quiet});
    CHECK(Test.Graph.Paste(Whole, FVector2()).IsOk());
    CHECK(Test.Flow.Nodes.Num() == 10);
}

TEST_CASE("An input with the name of a property has its value and its type until a link ends at it")
{
    FTestGraph Test;
    Test.Add("a", "Wait");
    Test.Add("n", "Number");
    FGraphNodeDesc Desc = Test.Graph.Describe(0);
    REQUIRE(Desc.FindPin("Seconds", true)->Property != nullptr);
    CHECK(Desc.FindPin("Seconds", true)->Type == FName("Float"));
    CHECK(Desc.FindPin("Waited", false)->Property == nullptr);
    CHECK(Desc.FindPin("Execute", true)->Property == nullptr);
    FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    CHECK(Picture.Nodes[0].Pins[2].Field == "Seconds");
    CHECK(Picture.Nodes[0].Pins[2].FieldWidth > 0.0f);
    CHECK_FALSE(Picture.Nodes[0].Pins[2].bLinked);
    Test.Link("na", "n", "a");
    Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    CHECK(Picture.Nodes[0].Pins[2].bLinked);
}

TEST_CASE("A pin that matters little shows once it is set, linked or its node is open")
{
    FTestGraph Test;
    Test.Add("a", "Wait");
    Test.Add("n", "Number");
    const auto Shows = [&Test](TArrayView<const FString> Open)
    {
        const FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "", {}, Open);
        return Picture.Nodes[0].Pins.ContainsByPredicate([](const FGraphPinView& Pin) { return Pin.Name == "Loops"; });
    };
    CHECK_FALSE(Shows({}));
    CHECK(LGraphLevelsLibrary::MakePicture(Test.Graph, "").Nodes[0].bUnfolds);
    const TArray<FString> Open = {"a"};
    CHECK(Shows(Open));
    Test.Flow.Nodes[0].Value.Find<FTestWaitStep>()->Loops = 3.0f;
    CHECK(Shows({}));
    CHECK_FALSE(LGraphLevelsLibrary::MakePicture(Test.Graph, "").Nodes[0].bUnfolds);
    Test.Flow.Nodes[0].Value.Find<FTestWaitStep>()->Loops = 1.0f;
    REQUIRE(Test.Graph.AddLink("n", "Value", "a", "Loops").IsOk());
    CHECK(Shows({}));
}

TEST_CASE("A box says its first problem in a few words, without its title")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Flow.Nodes[0].Value.Find<FTestSayStep>()->Loudness = 11;
    const TArray<FGraphProblem> Found = Test.Graph.FindProblems();
    REQUIRE(Found.Num() == 1);
    const FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "", Found);
    CHECK(Found[0].Message == FString::Format("{} is too loud", Picture.Nodes[0].Title));
    CHECK(Picture.Nodes[0].Problem == "Is too loud");
}

TEST_CASE("Everything in a box has its own place, and the summary stands between two pins without names")
{
    FGraphNodeDesc Desc;
    Desc.Title = "Dash";
    Desc.Summary = "2 points";
    Desc.AddInput("Needs", "Skill");
    Desc.AddOutput("Opens", "Skill");
    FGraphNodeLayout Layout = LGraphLayoutLibrary::Place(Desc);
    CHECK_FALSE(LGraphLayoutLibrary::HasLabel(Desc, 0));
    CHECK(Layout.Size.Y == LGraphLayoutLibrary::TitleHeight + LGraphLayoutLibrary::PinHeight + 8.0f);
    CHECK(Layout.Pins[0].X == LGraphLayoutLibrary::PinInset);
    CHECK(Layout.Pins[1].X == Layout.Size.X - LGraphLayoutLibrary::PinInset);
    CHECK(Layout.Lines.X > Layout.Pins[0].X);
    CHECK(Layout.LinesEnd < Layout.Pins[1].X);

    // A second input needs names, and the summary goes below the pins
    Desc.AddInput("A name with very many letters", "Skill");
    const float Before = Layout.Size.X;
    Layout = LGraphLayoutLibrary::Place(Desc);
    CHECK(LGraphLayoutLibrary::HasLabel(Desc, 0));
    CHECK_FALSE(LGraphLayoutLibrary::HasLabel(Desc, 1));
    CHECK(Layout.Size.X > Before);
    CHECK(Layout.Lines.Y > Layout.Pins[2].Y);
}

TEST_CASE("The kind says which values cannot be linked")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Flow.Nodes[0].Value.Find<FTestSayStep>()->Loudness = 0;
    Test.Flow.Nodes[1].Value.Find<FTestSayStep>()->Loudness = 9;
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("a", "Then", "b", "In")) == "That is too sudden.");
    CHECK(Test.Graph.AddLink("b", "Then", "a", "In").IsOk());
}

TEST_CASE("Nodes without pins are joined by arrows, also twice and to themselves")
{
    FTestGraph Test;
    Test.Add("walk", "State");
    Test.Add("run", "State");
    Test.Add("say", "Say");
    Test.Link("one", "walk", "run");
    Test.Link("two", "walk", "run");
    Test.Link("loop", "run", "run");
    REQUIRE(Test.Flow.Links.Num() == 3);
    REQUIRE(Test.Graph.Remove({"one"}).IsOk());
    REQUIRE(Test.Flow.Links.Num() == 2);
    CHECK(Test.Flow.Links[0].Id == "two");
    CHECK(FTestGraph::GetError(Test.Graph.AddLink("walk", "", "say", "In")).Contains("no pins"));
}

TEST_CASE("A removed node takes its links and what lies in it with it")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Link("ab", "a", "b");
    Test.Link("bc", "b", "c");
    REQUIRE(Test.Graph.AddGroup("Talk", {"a", "b"}).IsOk());
    REQUIRE(Test.Flow.Groups.Num() == 1);
    CHECK(Test.Flow.Links.Num() == 2);
    REQUIRE(Test.Graph.Remove({Test.Flow.Groups[0].Id}).IsOk());
    REQUIRE(Test.Flow.Nodes.Num() == 1);
    CHECK(Test.Flow.Nodes[0].Id == "c");
    CHECK(Test.Flow.Links.IsEmpty());
    CHECK(Test.Flow.Groups.IsEmpty());
    CHECK(Test.Graph.Remove({"a"}).IsError());
}

TEST_CASE("A group keeps the links as they are, and goes away without its nodes")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Link("ab", "a", "b");
    const TArray<FGraphLink> Before = Test.Flow.Links;
    const TResult<FString> Inner = Test.Graph.AddGroup("Inner", {"a"});
    REQUIRE(Inner.IsOk());
    CHECK(FTestGraph::GetError(Test.Graph.AddGroup("Outer", {"a", "b"})).Contains("same place"));
    const TResult<FString> Outer = Test.Graph.AddGroup("Outer", {*Inner, "b"});
    REQUIRE(Outer.IsOk());
    CHECK(Test.Flow.Links[0].From == Before[0].From);
    CHECK(Test.Flow.Links[0].To == Before[0].To);
    REQUIRE(Test.Graph.Ungroup(*Inner).IsOk());
    CHECK(Test.Flow.Nodes[0].Inside == *Outer);
    REQUIRE(Test.Graph.Ungroup(*Outer).IsOk());
    CHECK(Test.Flow.Nodes[0].Inside.IsEmpty());
    CHECK(Test.Flow.Nodes[1].Inside.IsEmpty());
}

TEST_CASE("A copy has new ids, its own links and its levels, and lies where it is pasted")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Flow.Nodes[0].Place = FVector2(100.0f, 50.0f);
    Test.Flow.Nodes[1].Place = FVector2(300.0f, 80.0f);
    Test.Flow.Nodes[0].Value.Find<FTestSayStep>()->Loudness = 4;
    Test.Link("ab", "a", "b");
    Test.Link("bc", "b", "c");
    Test.Flow.Links[0].Bends.Add(FVector2(200.0f, 60.0f));
    const FString Loose = Test.Graph.Copy({"a", "b"});
    const TResult<TArray<FString>> Pasted = Test.Graph.Paste(Loose, FVector2(0.0f, 500.0f));
    REQUIRE(Pasted.IsOk());
    REQUIRE(Pasted->Num() == 2);
    REQUIRE(Test.Flow.Nodes.Num() == 5);
    CHECK(Test.Flow.Nodes[3].Id != "a");
    CHECK(Test.Flow.Nodes[3].Place == FVector2(0.0f, 500.0f));
    CHECK(Test.Flow.Nodes[4].Place == FVector2(200.0f, 530.0f));
    CHECK(Test.Flow.Nodes[3].Value.Find<FTestSayStep>()->Loudness == 4);
    REQUIRE(Test.Flow.Links.Num() == 3);
    CHECK(Test.Flow.Links[2].From == Test.Flow.Nodes[3].Id);
    CHECK(Test.Flow.Links[2].To == Test.Flow.Nodes[4].Id);
    CHECK(Test.Flow.Links[2].Bends[0] == FVector2(100.0f, 510.0f));

    const TResult<FString> Group = Test.Graph.AddGroup("Talk", {"a", "b"});
    REQUIRE(Group.IsOk());
    const TResult<TArray<FString>> Whole = Test.Graph.Paste(Test.Graph.Copy({*Group}), FVector2());
    REQUIRE(Whole.IsOk());
    CHECK(Whole->Num() == 1);
    REQUIRE(Test.Flow.Groups.Num() == 2);
    REQUIRE(Test.Flow.Nodes.Num() == 7);
    CHECK(Test.Flow.Nodes[5].Inside == Test.Flow.Groups[1].Id);
    CHECK(Test.Graph.Paste("Hello", FVector2()).IsError());
}

TEST_CASE("Tidy places each node to the right of those that link to it, also around a loop")
{
    FTestGraph Test;
    Test.Add("d", "Say");
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Add("lone", "Say");
    Test.Link("ab", "a", "b");
    Test.Link("bc", "b", "c");
    Test.Link("cd", "c", "d");
    Test.Link("db", "d", "b");
    LGraphTidyLibrary::Place(Test.Graph, "");
    const auto GetPlace = [&Test](FStringView Id)
    {
        return Test.Flow.Nodes[Test.Graph.FindNode(Id)].Place;
    };
    const TArray<FString> Ids = {"a", "b", "c", "d", "lone"};
    for (int32 First = 0; First < Ids.Num(); ++First)
    {
        for (int32 Second = First + 1; Second < Ids.Num(); ++Second)
        {
            CHECK_FALSE(GetPlace(Ids[First]) == GetPlace(Ids[Second]));
        }
    }
    CHECK(GetPlace("a").X < GetPlace("b").X);
}

TEST_CASE("Tidy moves groups as boxes and keeps a comment around what lies in it")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Link("ab", "a", "b");
    Test.Link("bc", "b", "c");
    const TResult<FString> Group = Test.Graph.AddGroup("Talk", {"b"});
    REQUIRE(Group.IsOk());
    REQUIRE(Test.Graph.Move({"c"}, FVector2(0.0f, 300.0f)).IsOk());
    REQUIRE(Test.Graph.AddComment("Last", FVector2(-10.0f, 260.0f), FVector2(200.0f, 150.0f)).IsOk());
    const FVector2 Room = Test.Flow.Nodes[2].Place - Test.Flow.Comments[0].Place;
    const FVector2 Size = Test.Flow.Comments[0].Size;
    LGraphTidyLibrary::Place(Test.Graph, "");
    CHECK(Test.Flow.Nodes[0].Place.X < Test.Flow.Groups[0].Place.X);
    CHECK(Test.Flow.Groups[0].Place.X < Test.Flow.Nodes[2].Place.X);
    CHECK(Test.Flow.Nodes[2].Place - Test.Flow.Comments[0].Place == Room);
    CHECK(Test.Flow.Comments[0].Size == Size);
}

TEST_CASE("The picture of a level shows a group as one box with the pins that links from outside use")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Add("c", "Say");
    Test.Flow.Nodes[1].Place = FVector2(300.0f, 40.0f);
    Test.Link("ab", "a", "b");
    Test.Link("bc", "b", "c");
    FGraphPicture Top = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    REQUIRE(Top.Nodes.Num() == 3);
    REQUIRE(Top.Links.Num() == 2);
    CHECK(Top.Nodes[1].Place - Top.Nodes[1].Size * 0.5f == FVector2(300.0f, 40.0f));
    CHECK(Top.Links[0].Id == "ab");
    CHECK(Top.Nodes[0].Pins[Top.Links[0].Out].Name == "Then");
    CHECK(Top.Nodes[1].Pins[Top.Links[0].In].Name == "In");
    CHECK_FALSE(Top.Nodes[0].Pins[0].bLinked);
    CHECK(Top.Nodes[0].Pins[1].bLinked);

    const TResult<FString> Group = Test.Graph.AddGroup("Talk", {"b", "c"});
    REQUIRE(Group.IsOk());
    Top = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    REQUIRE(Top.Nodes.Num() == 2);
    CHECK(Top.Nodes[1].bGroup);
    CHECK(Top.Nodes[1].bOpens);
    CHECK_FALSE(Top.Nodes[0].bOpens);
    REQUIRE(Top.Nodes[1].Pins.Num() == 1);
    CHECK(Top.Nodes[1].Pins[0].Node == "b");
    CHECK(Top.Nodes[1].Pins[0].bInput);
    REQUIRE(Top.Links.Num() == 1);
    CHECK(Top.Links[0].To == 1);

    // Inside, the pin of the link that comes from outside still counts as used
    const FGraphPicture Inner = LGraphLevelsLibrary::MakePicture(Test.Graph, *Group);
    REQUIRE(Inner.Nodes.Num() == 2);
    REQUIRE(Inner.Links.Num() == 1);
    CHECK(Inner.Nodes[0].Pins[0].bLinked);
    CHECK(LGraphLevelsLibrary::GetLevel(Test.Graph, "b") == *Group);
    CHECK(LGraphLevelsLibrary::GetLevel(Test.Graph, "bc") == *Group);
    CHECK(LGraphLevelsLibrary::GetPath(Test.Graph, *Group).Num() == 1);
    CHECK(LGraphLevelsLibrary::GetName(Test.Graph, *Group) == "Talk");
}

TEST_CASE("Pins, lines, comments and what an area holds are found by their place")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Flow.Nodes[1].Place = FVector2(400.0f, 0.0f);
    Test.Link("ab", "a", "b");
    REQUIRE(Test.Graph.AddComment("Talk", FVector2(-20.0f, -40.0f), FVector2(700.0f, 200.0f)).IsOk());
    FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    const FVector2 Out = LGraphPicturesLibrary::GetLinkPlace(Picture.Nodes[0], Picture.Links[0].Out, false);
    const FVector2 In = LGraphPicturesLibrary::GetLinkPlace(Picture.Nodes[1], Picture.Links[0].In, true);
    CHECK(Out.X == Picture.Nodes[0].Size.X);
    CHECK(In.X == 400.0f);
    int32 Node = IndexNone;
    const FVector2 Pin = LGraphPicturesLibrary::GetPinPlace(Picture.Nodes[0], Picture.Links[0].Out, false);
    CHECK(Pin == Out - FVector2(LGraphLayoutLibrary::PinInset, 0.0f));
    CHECK(LGraphPicturesLibrary::FindPinAt(Picture, Pin + FVector2(4.0f, 0.0f), 6.0f, Node) == 1);
    CHECK(Node == 0);
    CHECK(LGraphPicturesLibrary::FindPinAt(Picture, Pin + FVector2(9.0f, 0.0f), 6.0f, Node) == IndexNone);
    CHECK(LGraphPicturesLibrary::FindLinkAt(Picture, (Out + In) * 0.5f, 4.0f) == 0);
    CHECK(LGraphPicturesLibrary::FindLinkAt(Picture, FVector2(288.0f, 120.0f), 4.0f) == IndexNone);
    Picture.Links[0].Bends.Add(FVector2(288.0f, 120.0f));
    CHECK(LGraphPicturesLibrary::FindLinkAt(Picture, FVector2(288.0f, 120.0f), 4.0f) == 0);
    CHECK(LGraphPicturesLibrary::FindCommentAt(Picture, FVector2(300.0f, -30.0f)) == 0);
    CHECK(LGraphPicturesLibrary::FindCommentAt(Picture, FVector2(300.0f, 100.0f)) == IndexNone);
    CHECK(LGraphPicturesLibrary::FindInside(Picture, FVector2(100.0f, 90.0f), FVector2(-10.0f, -10.0f)).Num() == 1);
    CHECK(LGraphPicturesLibrary::FindInside(Picture, FVector2(-30.0f, -50.0f), FVector2(900.0f, 300.0f)).Num() == 3);
}

TEST_CASE("A line that goes back passes below both boxes, and one with bends passes them in order")
{
    FTestGraph Test;
    Test.Add("a", "Say");
    Test.Add("b", "Say");
    Test.Flow.Nodes[1].Place = FVector2(300.0f, 0.0f);
    Test.Link("ba", "b", "a");
    FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    REQUIRE(Picture.Links.Num() == 1);
    CHECK(LGraphPicturesLibrary::GoesBack(Picture, Picture.Links[0]));
    const float Bottom = Picture.Nodes[0].Place.Y + Picture.Nodes[0].Size.Y * 0.5f;
    TArray<FVector2> Points = LGraphPicturesLibrary::MakeLine(Picture, Picture.Links[0]);
    float Low = 0.0f;
    for (const FVector2& Point : Points)
    {
        Low = LMathLibrary::Max(Low, Point.Y);
    }
    CHECK(Low > Bottom);
    CHECK(Points[0] == LGraphPicturesLibrary::GetLinkPlace(Picture.Nodes[1], Picture.Links[0].Out, false));
    CHECK(Points.Last() == LGraphPicturesLibrary::GetLinkPlace(Picture.Nodes[0], Picture.Links[0].In, true));

    Picture.Links[0].Bends = {FVector2(500.0f, 200.0f), FVector2(-50.0f, 200.0f)};
    CHECK_FALSE(LGraphPicturesLibrary::GoesBack(Picture, Picture.Links[0]));
    Points = LGraphPicturesLibrary::MakeLine(Picture, Picture.Links[0]);
    const int32 First = Points.IndexOfByPredicate([](const FVector2& Point) { return (Point - FVector2(500.0f, 200.0f)).Length() < 0.1f; });
    const int32 Second = Points.IndexOfByPredicate([](const FVector2& Point) { return (Point - FVector2(-50.0f, 200.0f)).Length() < 0.1f; });
    CHECK(First != IndexNone);
    CHECK(Second > First);
}

TEST_CASE("Problems name the node or the link")
{
    FTestGraph Test;
    REQUIRE(Test.Graph.FindProblems().Num() == 1);
    CHECK(Test.Graph.FindProblems()[0].Message == "The flow has no steps");
    Test.Add("a", "Say");
    Test.Add("c", "Choice");
    CHECK(Test.Graph.FindProblems().IsEmpty());
    Test.Flow.Nodes[0].Value.Find<FTestSayStep>()->Loudness = 11;
    Test.Flow.Nodes[1].Value.Find<FTestChoiceStep>()->Choices.Emplace().Id = "yes";
    Test.Link("yes-a", "c", "a");
    TArray<FGraphProblem> Problems = Test.Graph.FindProblems();
    REQUIRE(Problems.Num() == 1);
    CHECK(Problems[0].Part == "a");
    CHECK(Problems[0].Message.Contains("is too loud"));
    Test.Flow.Nodes[0].Value.Find<FTestSayStep>()->Loudness = 1;
    Test.Flow.Nodes[1].Value.Find<FTestChoiceStep>()->Choices.Clear();
    Problems = Test.Graph.FindProblems();
    REQUIRE(Problems.Num() == 1);
    CHECK(Problems[0].Part == "yes-a");
}

// A project with the kind of the tests and an empty graph, Talk
struct FGraphProject final
{
    FGraphProject()
    {
        FAssetTypeDesc Type = *Kinds.Registries.GetRegistry<MAssetTypeRegistry>().FindDesc("TestFlow");
        Project.AssetTypes.Register(MoveTemp(Type));
        FAuthoringCommandContext Context;
        Context.Assets = Project.Registry.Get();
        Context.AssetHistory = &Project.History;
        Context.Types = &Project.Types;
        Context.GraphKinds = &Kinds.Registries.GetRegistry<MGraphKindRegistry>();
        Context.SetClipboard = [this](FStringView Text)
        {
            Clipboard = FString(Text);
        };
        Context.GetClipboard = [this]()
        {
            return Clipboard;
        };
        Context.OnFilesChanged = [this]()
        {
            (void)Project.Registry->Rescan();
        };
        Commands.SetHistory(Project.Transactions);
        LAuthoringCommandsLibrary::RegisterAll(Commands, Context);
        (void)Run("asset.create Talk --type=TestFlow");
    }

    /** What the command line Line, which must work, gives */
    FCommandResult Run(FStringView Line)
    {
        TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Tool);
        REQUIRE_MESSAGE(Result.IsOk(), doctest::String(FString::Format("{}: {}", Line, Result.IsError() ? Result.GetError().Message : FString()).GetCStr()));
        return Result.StealValue();
    }

    /** The data of the asset now */
    [[nodiscard]] FString Read() const { return *LAssetFileLibrary::LoadText(LPathLibrary::Combine(Project.Content, "Talk.asset")); }

    FTestGraphKinds Kinds;

    MAuthoringTestProject Project;

    MCommandRegistry Commands;

    FString Clipboard;
};

TEST_CASE("Commands build a graph from nothing, and undo takes back one at a time")
{
    FGraphProject Test;
    (void)Test.Run("graph.add Talk --type=Say --id=hello");
    (void)Test.Run("graph.add Talk --type=Say --id=bye --from=hello --values={ Loudness = 3 }");
    (void)Test.Run("graph.note Talk --node=bye --text=The end");
    (void)Test.Run("graph.comment Talk --text=Greeting --around=hello,bye --id=box");
    const FString Whole = Test.Read();
    CHECK(Whole.Contains("[[TestFlow.Nodes]]\nId = \"bye\"\nPlace = [224.0, 0.0]\nNote = \"The end\"\nValue = { Type = \"Say\", Loudness = 3 }\n"));
    CHECK(Whole.Contains("From = \"hello\"\nOut = \"Then\"\nTo = \"bye\"\nIn = \"In\"\n"));
    CHECK(Whole.Contains("Text = \"Greeting\""));

    CHECK(Test.Run("graph.set Talk --part=bye --path=Loudness --value=5").Message == "Set Loudness of bye: 3 \xE2\x86\x92 5.");
    REQUIRE(Test.Project.Transactions.Undo().IsOk());
    CHECK(Test.Read() == Whole);
    CHECK(Test.Commands.RunLine("graph.set Talk --part=bye --path=Secret --value=5", EChangeSource::Tool).IsError());
    CHECK(Test.Commands.RunLine("graph.add Talk --type=Shout", EChangeSource::Tool).IsError());
    CHECK(Test.Commands.RunLine("graph.add Talk --type=Say --id=bye", EChangeSource::Tool).IsError());
    CHECK(Test.Commands.RunLine("graph.add Talk --type=Say --from=hello.Next", EChangeSource::Tool).IsError());
    CHECK(Test.Commands.RunLine("graph.show Rock", EChangeSource::Tool).IsError());
    CHECK(Test.Read() == Whole);

    (void)Test.Run("graph.set Talk --part=box --path=Hue --value=\"Teal\"");
    CHECK(Test.Run("graph.show Talk --part=box --path=Hue").Message == "\"Teal\"");
    const FCommandResult Shown = Test.Run("graph.show Talk");
    REQUIRE(Shown.Table.IsSet());
    REQUIRE(Shown.Table->Rows.Num() == 3);
    CHECK(Shown.Table->Rows[0][4] == "Then \xE2\x86\x92 bye.In");
    CHECK(Test.Run("graph.types TestFlow").Table->Rows.Num() == 6);
    CHECK(Test.Run("graph.check Talk").Table->Rows.IsEmpty());

    // Copied parts come back with ids of their own
    (void)Test.Run("graph.copy Talk --parts=hello,bye");
    (void)Test.Run("graph.paste Talk");
    CHECK(Test.Run("graph.show Talk").Table->Rows.Num() == 5);
}

TEST_CASE("A choice keeps its link when it moves in its list or gets another text")
{
    FGraphProject Test;
    (void)Test.Run("graph.add Talk --type=Choice --id=ask --values={ Choices = [{ Text = 'Yes' }, { Text = 'No' }] }");
    const FString Yes = Test.Run("graph.show Talk --part=ask --path=Choices[0].Id").Message.Replace("\"", "");
    const FString No = Test.Run("graph.show Talk --part=ask --path=Choices[1].Id").Message.Replace("\"", "");
    REQUIRE(Yes.Len() == 8);
    REQUIRE(Yes != No);
    (void)Test.Run("graph.add Talk --type=Say --id=great --from=ask." + Yes);
    (void)Test.Run(FString::Format("graph.set Talk --part=ask --path=Choices --value=[{{ Id = '{}', Text = 'Nope' }}, {{ Id = '{}', Text = 'Yes' }}]", No, Yes));
    CHECK(Test.Run("graph.check Talk").Table->Rows.IsEmpty());
    CHECK(Test.Read().Contains(FString::Format("Out = \"{}\"\nTo = \"great\"", Yes)));

    // The copy of a choice is another one
    (void)Test.Run(FString::Format("graph.set Talk --part=ask --path=Choices --value=[{{ Id = '{}' }}, {{ Id = '{}' }}]", Yes, Yes));
    CHECK(Test.Run("graph.show Talk --part=ask --path=Choices[0].Id").Message.Contains(Yes));
    CHECK_FALSE(Test.Run("graph.show Talk --part=ask --path=Choices[1].Id").Message.Contains(Yes));
}

TEST_CASE("A node whose type no module has stays in the file with its values and its links")
{
    FGraphProject Test;
    (void)Test.Run("graph.add Talk --type=Say --id=hello");
    (void)Test.Run("graph.add Talk --type=Say --id=bye --from=hello");
    const FString File = LPathLibrary::Combine(Test.Project.Content, "Talk.asset");
    REQUIRE(LAssetFileLibrary::SaveData(File, Test.Read().Replace("Value = { Type = \"Say\" }", "Value = { Type = \"Dance\", Steps = 7 }")).IsOk());
    (void)Test.Run("graph.move Talk --parts=hello --by=[10,20]");
    CHECK(Test.Read().Contains("Value = { Type = \"Dance\", Steps = 7 }"));
    CHECK(Test.Read().Contains("From = \"hello\""));
    const FCommandResult Checked = Test.Run("graph.check Talk");
    REQUIRE(Checked.Table->Rows.Num() == 2);
    CHECK(Checked.Table->Rows[0][1].Contains("Dance"));
}

TEST_CASE("A field without a pin shows on the node, and nothing links to it")
{
    FTestGraph Test;
    Test.Add("a", "State");
    Test.Add("b", "State");
    Test.Add("n", "Number");
    const FGraphNodeDesc Desc = Test.Graph.Describe(0);
    REQUIRE(Desc.Pins.Num() == 1);
    REQUIRE(Desc.Pins[0].Property != nullptr);
    CHECK(Desc.Pins[0].Property->Options == "TestAnimations");
    CHECK_FALSE(Desc.HasPins());
    CHECK(Desc.FindPin("Plays", true) == nullptr);

    // Two such nodes are joined by an arrow, and no value goes into the field
    CHECK(Test.Graph.CheckLink("n", "Value", "a", "Plays").IsError());
    CHECK(Test.Graph.AddLinkAnywhere("n", "", "a", "").IsError());
    CHECK(Test.Graph.AddLinkAnywhere("a", "", "b", "").IsOk());

    // The view has the field, and the mouse finds no pin there
    const FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Test.Graph, "");
    const FGraphNodeView& Node = Picture.Nodes[0];
    REQUIRE(Node.Pins.Num() == 1);
    CHECK_FALSE(Node.Pins[0].bLinks);
    CHECK(Node.Pins[0].Field == "Plays");
    int32 Found = IndexNone;
    CHECK(LGraphPicturesLibrary::FindPinAt(Picture, LGraphPicturesLibrary::GetPinPlace(Node, 0, true), 20.0f, Found) == IndexNone);
}
