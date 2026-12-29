#include "Authoring/Graphs/Objects/MGraph.h"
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
        Context.FileHistory = &Project.FileHistory;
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
