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
