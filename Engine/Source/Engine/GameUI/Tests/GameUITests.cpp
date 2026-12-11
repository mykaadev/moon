#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetKeys.h"
#include "GameUI/Library/FWidgetLayout.h"
#include "Input/Library/FInputActionFile.h"
#include "Input/MInput.h"

#include <doctest/doctest.h>

TEST_CASE("A widget file reads into a tree whose children name parents before them, with clear errors")
{
    const TResult<FWidgetTree> Tree = FWidgetFile::ParseTree(R"(
[Widget]
Styles = "8cf913e2-72b4-4c3a-9218-093f128ead01"
Height = 1080

[[Node]]
Name = "Panel"
Anchor = "BottomRight"
Offset = [20, 10]
Size = [200, 100]

[[Node]]
Name = "Score"
Kind = "Text"
Parent = "Panel"
Anchor = "Center"
Text = "SCORE {Score}"
Visible = "!Paused"
)",
        "Hud.widget");
    REQUIRE(Tree.IsOk());
    REQUIRE(Tree->Nodes.Num() == 2);
    CHECK(Tree->Styles.IsValid());
    CHECK(Tree->Height == 1080.0f);
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"", "Plain.widget")->Height == 720.0f);
    CHECK(Tree->Nodes[1].Parent == 0);
    CHECK(Tree->Nodes[1].Kind == EWidgetKind::Text);
    CHECK(Tree->Nodes[0].Anchor == EWidgetAnchor::BottomRight);
    CHECK(Tree->Line == 2);
    CHECK(Tree->Nodes[0].Line == 6);
    CHECK(Tree->Nodes[1].Line == 12);

    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nParent = \"B\"", "Bad.widget").GetError().Message.Contains("no widget before it"));
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nAnchor = \"Middle\"", "Bad.widget").GetError().Message.Contains("TopLeft, Top, TopRight"));
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nSize = [1]", "Bad.widget").IsError());

    const TResult<FWidgetStyleSet> Styles = FWidgetFile::ParseStyles("[[Style]]\nName = \"Hud\"\nFontSize = 30\nColor = \"#E4E7ECFF\"\n", "Game.style");
    REQUIRE(Styles.IsOk());
    CHECK(Styles->Styles[0].FontSize == 30.0f);
    CHECK(Styles->Styles[0].Color == FColor::FromHex(0xE4E7EC));
    CHECK(FWidgetFile::ParseStyles("[[Style]]\nName = \"Hud\"\nColor = \"red\"\n", "Game.style").IsError());
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nImage = \"not an id\"\n", "Bad.widget").IsError());
    CHECK(FWidgetFile::ParseStyles("[[Style]]\nName = \"Hud\"\nFont = \"\"\n", "Game.style").IsError());
}

TEST_CASE("Widgets keep to their anchors as the screen changes size, and read their bindings")
{
    FWidgetTree Tree;
    Tree.Nodes.Add({.Name = "Corner", .Anchor = EWidgetAnchor::BottomRight, .Offset = {20.0f, 10.0f}, .Size = {200.0f, 100.0f}});
    Tree.Nodes.Add({.Name = "Label", .Kind = EWidgetKind::Text, .Parent = 0, .Anchor = EWidgetAnchor::Center, .Text = "ORE {Ore}", .Visible = "Playing"});
    Tree.Nodes.Add({.Name = "Cover", .Anchor = EWidgetAnchor::Fill, .Offset = {5.0f, 5.0f}});
    FWidgetBindings Bindings;
    Bindings.Texts.Add("Ore", "12");
    const auto Measure = [](const FWidgetNode&, FStringView Text)
    {
        return FVector2{static_cast<float>(Text.Len()) * 10.0f, 20.0f};
    };
    const TArray<FWidgetRect> Rects = FWidgetLayout::Arrange(Tree, {1280.0f, 720.0f}, 1.0f, Bindings, Measure);
    CHECK(Rects[0].Position.X == 1060.0f);
    CHECK(Rects[0].Position.Y == 610.0f);
    CHECK(Rects[1].Size.X == 60.0f);
    CHECK(Rects[1].Position.X == 1130.0f);
    CHECK_FALSE(Rects[1].bShown);
    CHECK(Rects[2].Size.X == 1270.0f);
    CHECK(FWidgetLayout::ResolveText("ORE {Ore} {Missing}", Bindings) == "ORE 12 {Missing}");
    Bindings.Flags.Add("Playing", true);
    CHECK(FWidgetLayout::Arrange(Tree, {640.0f, 360.0f}, 1.0f, Bindings, Measure)[1].bShown);
}

// Expected values worked out by hand: at 2 pixels to each unit, the point (200, 100) is (100, 50) in units
TEST_CASE("A widget that follows a point keeps to its anchor around it, and hides with its children while the point is unbound")
{
    const TResult<FWidgetTree> Read = FWidgetFile::ParseTree("[[Node]]\nName = \"Marker\"\nFollow = \"Bay\"\n", "Marker.widget");
    REQUIRE(Read.IsOk());
    CHECK(Read->Nodes[0].Follow == "Bay");

    FWidgetTree Tree;
    Tree.Nodes.Add({.Name = "Marker", .Follow = "Bay", .Anchor = EWidgetAnchor::Bottom, .Offset = {0.0f, 4.0f}, .Size = {20.0f, 10.0f}});
    Tree.Nodes.Add({.Name = "Dot", .Parent = 0, .Anchor = EWidgetAnchor::TopLeft, .Offset = {2.0f, 3.0f}, .Size = {4.0f, 4.0f}});
    FWidgetBindings Bindings;
    Bindings.Points.Add("Bay", FVector2{200.0f, 100.0f});

    // Bottom sits above the point, 4 inward from it, and centered across it; the child sits in it as usual; all doubled to pixels
    const TArray<FWidgetRect> Rects = FWidgetLayout::Arrange(Tree, {400.0f, 200.0f}, 2.0f, Bindings, {});
    CHECK(Rects[0].Position.Equals({180.0f, 72.0f}));
    CHECK(Rects[0].Size.Equals({40.0f, 20.0f}));
    CHECK(Rects[0].bShown);
    CHECK(Rects[1].Position.Equals({184.0f, 78.0f}));
    CHECK(Rects[1].bShown);

    const TArray<FWidgetRect> Unbound = FWidgetLayout::Arrange(Tree, {400.0f, 200.0f}, 2.0f, FWidgetBindings{}, {});
    CHECK_FALSE(Unbound[0].bShown);
    CHECK_FALSE(Unbound[1].bShown);
}

TEST_CASE("A widget that follows a bound point still hides by its own flag and with a hidden parent")
{
    FWidgetTree Tree;
    Tree.Nodes.Add({.Name = "Group", .Anchor = EWidgetAnchor::Fill, .Visible = "Driving"});
    Tree.Nodes.Add({.Name = "Marker", .Parent = 0, .Follow = "Bay", .Size = {20.0f, 10.0f}, .Visible = "HasCargo"});
    FWidgetBindings Bindings;
    Bindings.Points.Add("Bay", FVector2{100.0f, 50.0f});
    Bindings.Flags.Add("Driving", true);
    Bindings.Flags.Add("HasCargo", true);
    CHECK(FWidgetLayout::Arrange(Tree, {200.0f, 100.0f}, 1.0f, Bindings, {})[1].bShown);

    Bindings.Flags.Add("HasCargo", false);
    CHECK_FALSE(FWidgetLayout::Arrange(Tree, {200.0f, 100.0f}, 1.0f, Bindings, {})[1].bShown);

    Bindings.Flags.Add("HasCargo", true);
    Bindings.Flags.Add("Driving", false);
    CHECK_FALSE(FWidgetLayout::Arrange(Tree, {200.0f, 100.0f}, 1.0f, Bindings, {})[1].bShown);
}

TEST_CASE("Widgets get an action's keys as Keys texts")
{
    static constexpr const char* DashActions = R"(
[Contexts.Flight.Actions.Dash]
Bindings = [{ Input = "Keyboard.Space", Trigger = "Pressed" }, { Input = "Gamepad.South", Trigger = "Pressed" }]
)";

    MInput Input;
    const TResult<FInputActionSet> Set = FInputActionFile::Parse(DashActions, "Test.input");
    REQUIRE(Set.IsOk());
    REQUIRE(Input.AddActions(*Set).IsOk());

    FWidgetBindings Bindings;
    FWidgetKeys::Add(Bindings, Input, true);
    REQUIRE(Bindings.Texts.Find("Keys.Dash") != nullptr);
    CHECK(*Bindings.Texts.Find("Keys.Dash") == "SPACE");
}
