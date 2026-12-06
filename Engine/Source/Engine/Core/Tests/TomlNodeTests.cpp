#include "Toml/FTomlNode.h"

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
    CHECK(Window["Scale"].IsFloat());
    CHECK(Window["VSync"].GetBool() == true);
    CHECK_FALSE(Window["VSync"].GetString().IsSet());
    CHECK(Window["Size"].Num() == 2);
    CHECK(Window["Size"].At(1).GetNumber() == 4.5);
    CHECK_FALSE(Window["Size"].At(2).IsValid());
    CHECK(Root->AtPath("Window.Width").GetInteger() == int64{1280});
    CHECK(Root->AtPath("Node[1].Id").GetInteger() == int64{2});

    // Each node keeps the document alive, and every lookup on a missing node is empty too
    TArray<FTomlNode> Nodes = (*Root)["Node"].GetItems();
    REQUIRE(Nodes.Num() == 2);
    CHECK(Nodes[0]["Id"].GetInteger() == int64{1});
    CHECK_FALSE((*Root)["Missing"]["Deeper"].At(0).IsValid());
    CHECK((*Root)["Missing"].GetString().Get("Default") == "Default");
    CHECK((*Root)["Missing"].Num() == 0);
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
