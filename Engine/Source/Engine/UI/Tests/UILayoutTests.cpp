#include "UI/Data/FUILayout.h"
#include "UI/Library/FUILayouts.h"

#include <doctest/doctest.h>

// A layout with every kind of entry: a split, the central area, a tab stack with docks,
// a floating panel and the open state
static FUILayout MakeDebugLayout()
{
    FUILayout Layout;
    Layout.Name = "Debug";
    Layout.bModified = true;

    FUILayoutNode Root;
    Root.Id = 1;
    Root.bSplit = true;
    Root.Axis = 'Y';
    Root.Ratio = 0.7f;
    Root.Children[0] = 2;
    Root.Children[1] = 3;

    FUILayoutNode Center;
    Center.Id = 2;
    Center.bCentral = true;

    FUILayoutNode Bottom;
    Bottom.Id = 3;
    Bottom.Tabs = {"Debug.Output", "Debug.Insights"};
    Bottom.Active = "Debug.Insights";
    Bottom.Docks = {EUIDock::Bottom};

    Layout.Nodes = {Root, Center, Bottom};
    Layout.Floating = {{"Debug.Stats", {40.0f, 60.0f}, {320.0f, 240.0f}}};
    Layout.Panels.Open = {"Debug.Insights", "Debug.Output", "Debug.Stats"};
    Layout.Panels.Closed = {"Removed.Plugin"};
    return Layout;
}

// The format is the one approved on the design canvas: a flat list of nodes, splits with
// an axis, the first child's ratio and two children, tab stacks with an active tab
TEST_CASE("A layout file keeps every node, floating panel and open state through a save and load")
{
    const FUILayout Original = MakeDebugLayout();
    const FString Text = FUILayouts::ToToml(Original);
    CHECK(Text.Contains("[[Node]]\nId = 1\nSplit = \"Y\"\nRatio = 0.7\nChildren = [2, 3]"));
    CHECK(Text == FUILayouts::ToToml(MakeDebugLayout()));

    const TResult<FUILayout> Loaded = FUILayouts::Parse(Text, "Debug.toml");
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Name == "Debug");
    CHECK(Loaded->bModified);
    REQUIRE(Loaded->Nodes.Num() == 3);
    CHECK(Loaded->Nodes[0].bSplit);
    CHECK(Loaded->Nodes[0].Axis == 'Y');
    CHECK(Loaded->Nodes[0].Ratio == doctest::Approx(0.7f));
    CHECK(Loaded->Nodes[1].bCentral);
    CHECK(Loaded->Nodes[2].Tabs == TArray<FString>{"Debug.Output", "Debug.Insights"});
    CHECK(Loaded->Nodes[2].Active == "Debug.Insights");
    CHECK(Loaded->Nodes[2].Docks == TArray<EUIDock>{EUIDock::Bottom});
    REQUIRE(Loaded->Floating.Num() == 1);
    CHECK(Loaded->Floating[0].Panel == "Debug.Stats");
    CHECK(Loaded->Floating[0].Size.Equals({320.0f, 240.0f}));
    CHECK(Loaded->Panels.Closed == TArray<FString>{"Removed.Plugin"});
    CHECK(FUILayouts::ToToml(*Loaded) == Text);
}

TEST_CASE("A layout file with a broken tree or a newer format is refused with the reason")
{
    const TResult<FUILayout> MissingChild = FUILayouts::Parse("[[Node]]\nId = 1\nSplit = \"X\"\nRatio = 0.5\nChildren = [2, 9]\n\n[[Node]]\nId = 2\nTabs = []\n", "Broken.toml");
    REQUIRE(MissingChild.IsError());
    CHECK(MissingChild.GetError().Message.Contains("9"));

    const TResult<FUILayout> Newer = FUILayouts::Parse("[Layout]\nName = \"Future\"\nFormat = 99\n", "Future.toml");
    REQUIRE(Newer.IsError());
    CHECK(Newer.GetError().Message.Contains("newer"));
}

TEST_CASE("The central area is found anywhere below a node")
{
    const FUILayout Layout = MakeDebugLayout();
    CHECK(FUILayouts::ContainsCentral(Layout, 1));
    CHECK(FUILayouts::ContainsCentral(Layout, 2));
    CHECK_FALSE(FUILayouts::ContainsCentral(Layout, 3));
}

TEST_CASE("Names with quotes and backslashes are written in double quotes and read back unchanged")
{
    FUILayout Layout;
    Layout.Name = "Mine \"best\" C:\\Layouts";
    const FString Text = FUILayouts::ToToml(Layout);
    CHECK(Text.Contains("Name = \"Mine \\\"best\\\" C:\\\\Layouts\""));

    const TResult<FUILayout> Loaded = FUILayouts::Parse(Text, "Quoted.toml");
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Name == Layout.Name);
}

TEST_CASE("Layout numbers are written to three decimals and read back as written")
{
    FUILayout Layout = MakeDebugLayout();
    Layout.Nodes[0].Ratio = 0.333333f;
    Layout.Floating[0].Position = {-1920.25f, 12345.678f};
    Layout.Floating[0].Size = {2000000.0f, 0.0004f};
    const FString Text = FUILayouts::ToToml(Layout);
    CHECK(Text.Contains("Ratio = 0.333\n"));

    const TResult<FUILayout> Loaded = FUILayouts::Parse(Text, "Numbers.toml");
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Nodes[0].Ratio == doctest::Approx(0.333f));
    CHECK(Loaded->Floating[0].Position.Equals({-1920.25f, 12345.678f}));
    CHECK(Loaded->Floating[0].Size.Equals({2000000.0f, 0.0f}));
    CHECK(FUILayouts::ToToml(*Loaded) == Text);
}

TEST_CASE("A layout's shape names its splits, tabs, floating and open panels, without sizes")
{
    FUILayout Layout = MakeDebugLayout();
    const FString Shape = FUILayouts::GetShape(Layout);
    CHECK(Shape == FString("1:Y2,3;2:[];3:[Debug.Output,Debug.Insights];F[Debug.Stats];O[Debug.Insights,Debug.Output,Debug.Stats]"));
    Layout.Nodes[0].Ratio = 0.2f;
    CHECK(FUILayouts::GetShape(Layout) == Shape);
}

TEST_CASE("A layout's panel ids come from its tabs, floating panels and open and closed lists, once each")
{
    const TArray<FString> Ids = FUILayouts::GetPanelIds(MakeDebugLayout());
    const TArray<FString> Expected = {"Debug.Insights", "Debug.Output", "Debug.Stats", "Removed.Plugin"};
    CHECK(Ids == Expected);
}

TEST_CASE("The UI module's preset is Default, and a preset's name cannot name a saved layout")
{
    const TArray<FString> Names = FUILayouts::GetNames("");
    REQUIRE(Names.Num() == 1);
    CHECK(Names[0] == FString("Default"));
    CHECK(FUILayouts::IsPreset("dEFAULT"));
    CHECK(FUILayouts::Find("Default", "").IsOk());
    CHECK(FUILayouts::CheckName("Default").IsError());
    CHECK(FUILayouts::Find("Mine", "").IsError());
}

TEST_CASE("A saved layout's name has only letters, digits, spaces, '-' and '_'")
{
    CHECK(FUILayouts::CheckName("My layout_2-b").IsOk());
    CHECK(FUILayouts::CheckName("").IsError());
    CHECK(FUILayouts::CheckName("a/b").IsError());
}
