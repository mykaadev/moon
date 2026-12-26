#include "Core/Toml/Types/FTomlNode.h"

#include <doctest/doctest.h>

TEST_CASE("A TOML node reads tables, arrays and values, and missing paths read as empty")
{
    const TResult<FTomlNode> Root = FTomlNode::Parse("Title = \"Moon\"\n"
                                                     "[Window]\nWidth = 1280\nScale = 1.5\nVSync = true\nSize = [3, 4.5]\n"
                                                     "[[Node]]\nId = 1\n[[Node]]\nId = 2\n");
    REQUIRE(Root.IsOk());
    CHECK(Root->IsTable());
    CHECK((*Root)["Title"].GetString() == FString("Moon"));
    const FTomlNode Window = (*Root)["Window"];
    CHECK(Window.GetKeys() == TArray<FString>{"Scale", "Size", "VSync", "Width"});
    CHECK(Window["Width"].GetInteger() == int64{1280});
    CHECK(Window["Width"].GetNumber() == 1280.0);
    CHECK_FALSE(Window["Scale"].GetInteger().IsSet());
    CHECK(Window["Scale"].GetFloat() == 1.5f);
    CHECK(Window["Width"].GetInt32() == 1280);
    CHECK(Window["VSync"].GetBool() == true);
    CHECK_FALSE(Window["VSync"].GetString().IsSet());
    CHECK(Window["Size"].GetItems().Num() == 2);
    CHECK(Window["Size"].AtPath("[1]").GetNumber() == 4.5);
    CHECK_FALSE(Window["Size"].AtPath("[2]").IsValid());
    CHECK(Root->AtPath("Window.Width").GetInteger() == int64{1280});
    CHECK(Root->AtPath("Node[1].Id").GetInteger() == int64{2});

    // Each node keeps the document alive, and every lookup on a missing node is empty too
    TArray<FTomlNode> Nodes = (*Root)["Node"].GetItems();
    REQUIRE(Nodes.Num() == 2);
    CHECK(Nodes[0]["Id"].GetInteger() == int64{1});
    CHECK_FALSE((*Root)["Missing"]["Deeper"].AtPath("[0]").IsValid());
    CHECK((*Root)["Missing"].GetString().Get("Default") == "Default");
    CHECK((*Root)["Missing"].GetItems().IsEmpty());
}

TEST_CASE("The keys of a TOML table come sorted, or in the order of the text")
{
    const TResult<FTomlNode> Root = FTomlNode::Parse("[Parts.Turn]\nSpeed = 1\n[Parts.Aim]\nZoom = 2\nAngle = 1\n[Parts.Turn.More]\nA = 1\n[Parts.Blink]\n");
    REQUIRE(Root.IsOk());
    const FTomlNode Parts = (*Root)["Parts"];
    CHECK(Parts.GetKeys() == TArray<FString>{"Aim", "Blink", "Turn"});
    CHECK(Parts.GetKeysInOrder() == TArray<FString>{"Turn", "Aim", "Blink"});
    CHECK(Parts["Aim"].GetKeysInOrder() == TArray<FString>{"Zoom", "Angle"});
    CHECK(Parts["Aim"]["Zoom"].GetKeysInOrder().IsEmpty());
    CHECK((*Root)["Missing"].GetKeysInOrder().IsEmpty());
}

TEST_CASE("A TOML parse error names the source and the line")
{
    const TResult<FTomlNode> Named = FTomlNode::Parse("A = 1\nB = \n", "Game.toml");
    REQUIRE(Named.IsError());
    CHECK(Named.GetError().Message.StartsWith("Game.toml:2: "));
    const TResult<FTomlNode> Unnamed = FTomlNode::Parse("A = [");
    REQUIRE(Unnamed.IsError());
    CHECK(Unnamed.GetError().Message.StartsWith("line 1: "));
}

TEST_CASE("A TOML node reads numbers into narrow types only when they fit")
{
    const TResult<FTomlNode> Root = FTomlNode::Parse("Big = 3000000000\nSmall = -7\nTenth = 0.1\nWhole = 2\n");
    REQUIRE(Root.IsOk());
    CHECK_FALSE((*Root)["Big"].GetInt32().IsSet());
    CHECK((*Root)["Small"].GetInt32() == -7);
    CHECK((*Root)["Tenth"].GetFloat() == 0.1f);
    CHECK((*Root)["Whole"].GetFloat() == 2.0f);
    CHECK_FALSE((*Root)["Tenth"].GetInt32().IsSet());
}

TEST_CASE("A TOML value parses alone, and text with more than one value is empty")
{
    CHECK(FTomlNode::ParseValue("[1, 2]").GetItems().Num() == 2);
    CHECK(FTomlNode::ParseValue("\"Moon\"").GetString() == FString("Moon"));
    CHECK_FALSE(FTomlNode::ParseValue("1\nOther = 2").IsValid());
    CHECK_FALSE(FTomlNode::ParseValue("[1,").IsValid());
}

TEST_CASE("A TOML array reads as strings or numbers, skipping other items")
{
    const TResult<FTomlNode> Root = FTomlNode::Parse("Tabs = [\"Scene\", 3, \"Details\"]\nRect = [1, 2.5, \"x\", -4]\n");
    REQUIRE(Root.IsOk());
    CHECK((*Root)["Tabs"].GetStrings() == TArray<FString>{"Scene", "Details"});
    CHECK((*Root)["Rect"].GetNumbers() == TArray<double>{1.0, 2.5, -4.0});
    CHECK((*Root)["Missing"].GetStrings().IsEmpty());
}
