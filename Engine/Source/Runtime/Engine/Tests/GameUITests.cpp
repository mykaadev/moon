#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetLayout.h"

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
)", "Hud.widget");
    REQUIRE(Tree.IsOk());
    REQUIRE(Tree->Nodes.Num() == 2);
    CHECK(Tree->Styles.IsValid());
    CHECK(Tree->Height == 1080.0f);
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"", "Plain.widget")->Height == 720.0f);
    CHECK(Tree->Nodes[1].Parent == 0);
    CHECK(Tree->Nodes[1].Kind == EWidgetKind::Text);
    CHECK(Tree->Nodes[0].Anchor == EWidgetAnchor::BottomRight);

    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nParent = \"B\"", "Bad.widget").GetError().Message.Contains("no widget before it"));
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nAnchor = \"Middle\"", "Bad.widget").GetError().Message.Contains("TopLeft, Top, TopRight"));
    CHECK(FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nSize = [1]", "Bad.widget").IsError());

    const TResult<FWidgetStyleSet> Styles = FWidgetFile::ParseStyles("[[Style]]\nName = \"Hud\"\nFontSize = 30\nColor = \"#E4E7ECFF\"\n", "Game.style");
    REQUIRE(Styles.IsOk());
    CHECK(Styles->Styles[0].FontSize == 30.0f);
    CHECK(Styles->Styles[0].Color == FColor::FromHex(0xE4E7EC));
    CHECK(FWidgetFile::ParseStyles("[[Style]]\nName = \"Hud\"\nColor = \"red\"\n", "Game.style").IsError());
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
    const TArray<FWidgetRect> Rects = FWidgetLayout::Arrange(Tree, {1280.0f, 720.0f}, Bindings, Measure);
    CHECK(Rects[0].Position.X == 1060.0f);
    CHECK(Rects[0].Position.Y == 610.0f);
    CHECK(Rects[1].Size.X == 60.0f);
    CHECK(Rects[1].Position.X == 1130.0f);
    CHECK_FALSE(Rects[1].bShown);
    CHECK(Rects[2].Size.X == 1270.0f);
    CHECK(FWidgetLayout::ResolveText("ORE {Ore} {Missing}", Bindings) == "ORE 12 {Missing}");
    Bindings.Flags.Add("Playing", true);
    CHECK(FWidgetLayout::Arrange(Tree, {640.0f, 360.0f}, Bindings, Measure)[1].bShown);
}

// Expected values worked out by hand: the point (0.5, 0.5) of a 200 by 100 screen is (100, 50)
TEST_CASE("A widget that follows a point keeps to its anchor around it, and hides with its children while the point is unbound")
{
    const TResult<FWidgetTree> Read = FWidgetFile::ParseTree("[[Node]]\nName = \"Marker\"\nFollow = \"Bay\"\n", "Marker.widget");
    REQUIRE(Read.IsOk());
    CHECK(Read->Nodes[0].Follow == "Bay");

    FWidgetTree Tree;
    Tree.Nodes.Add({.Name = "Marker", .Follow = "Bay", .Anchor = EWidgetAnchor::Bottom, .Offset = {0.0f, 4.0f}, .Size = {20.0f, 10.0f}});
    Tree.Nodes.Add({.Name = "Dot", .Parent = 0, .Anchor = EWidgetAnchor::TopLeft, .Offset = {2.0f, 3.0f}, .Size = {4.0f, 4.0f}});
    FWidgetBindings Bindings;
    Bindings.Points.Add("Bay", FVector2{0.5f, 0.5f});

    // Bottom sits above the point, 4 inward from it, and centered across it; the child sits in it as usual
    const TArray<FWidgetRect> Rects = FWidgetLayout::Arrange(Tree, {200.0f, 100.0f}, Bindings, {});
    CHECK(Rects[0].Position.Equals({90.0f, 36.0f}));
    CHECK(Rects[0].Size.Equals({20.0f, 10.0f}));
    CHECK(Rects[0].bShown);
    CHECK(Rects[1].Position.Equals({92.0f, 39.0f}));
    CHECK(Rects[1].bShown);

    const TArray<FWidgetRect> Unbound = FWidgetLayout::Arrange(Tree, {200.0f, 100.0f}, FWidgetBindings{}, {});
    CHECK_FALSE(Unbound[0].bShown);
    CHECK_FALSE(Unbound[1].bShown);
}
