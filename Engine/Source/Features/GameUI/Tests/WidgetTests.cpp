#include "Core/CoreMinimal.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "WidgetTestTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

static constexpr FStringView Hud = "# The HUD of a test\n\n"
                                   "[Widget]\nHeight = 1080.0\n\n"
                                   "[[Node]]\nName = \"Box\"\nAnchor = \"Center\"\nSize = [200.0, 100.0]\n\n"
                                   "[[Node]]\nName = \"Score\"\nType = \"Text\"\nParent = \"Box\"\nText = \"SCORE {Score}\"\n\n"
                                   "[[Node]]\nName = \"Dial\"\nType = \"Custom\"\nClass = \"TestDial\"\nValues = { Range = 45.0 }\n";

TEST_CASE("A widget file is written as it was read, with the values of a game's own widget")
{
    MWidgetTypeRegistry Types;
    Types.Register<WTestDialWidget>();
    const TResult<FWidgetTree> Tree = LWidgetFileLibrary::ParseTree(Hud, "Hud.widget", Types);
    REQUIRE(Tree.IsOk());
    CHECK(static_cast<const WTestDialWidget*>(Tree->Nodes[2].Object.Widget.Get())->Range == 45.0f);
    CHECK(Tree->Nodes[1].ParentIndex == 0);
    CHECK(Tree->Nodes[2].Line == 17);
    CHECK(LWidgetFileLibrary::WriteTree(*Tree, "# The HUD of a test\n") == Hud);
}

TEST_CASE("A widget reads a component's property by its name")
{
    MComponentRegistry Types;
    Types.Register<CTestHealthComponent>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    const MWidgetTypeRegistry Widgets;
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree("[[Node]]\nName = \"A\"\nType = \"Text\"\nText = \"{TestHealth.Current} of {Lives}\"\n"
                                                     "Value = \"TestHealth.Current / TestHealth.Max\"\nVisible = \"!TestHealth.bHurt\"\n",
        "Hud.widget", Widgets);
    TArray<FWidgetPath> Paths;
    const TArray<FWidgetBindingName> Names = LWidgetPathsLibrary::GetNames(Tree);
    REQUIRE(Names.Num() == 4);
    for (const FWidgetBindingName& Name : Names)
    {
        const TResult<TOptional<FWidgetPath>> Path = LWidgetPathsLibrary::Parse(Name, Types);
        REQUIRE(Path.IsOk());
        if (Path->IsSet())
        {
            Paths.Add(Path->GetValue());
        }
    }
    CHECK(Paths.Num() == 3);

    // Nothing has the component yet, then an entity does
    FWidgetBindings Bindings;
    LWidgetPathsLibrary::AddValues(Paths, *World, Bindings);
    CHECK(Bindings.Texts.IsEmpty());
    World->CreateEntity("Player").AddComponent<CTestHealthComponent>();
    for (int32 Drawing = 0; Drawing < 20; ++Drawing)
    {
        LWidgetPathsLibrary::AddValues(Paths, *World, Bindings);
    }
    CHECK(*Bindings.Texts.Find("TestHealth.Current") == "30");
    CHECK(*Bindings.Numbers.Find("TestHealth.Current / TestHealth.Max") == 0.25f);
    CHECK(LWidgetLayoutLibrary::IsShown(Tree.Nodes[0], Bindings) == false);

    const FWidgetBindingName Wrong = FWidgetBindingName("TestHealth.Curent", EWidgetBinding::Text);
    CHECK(LWidgetPathsLibrary::Parse(Wrong, Types).IsError());
}

