#include "Core/CoreMinimal.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FWidgetClick.h"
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

TEST_CASE("A widget file names the widget and the key that is wrong")
{
    const MWidgetTypeRegistry Types;
    const auto GetProblem = [&Types](FStringView Text)
    {
        const TResult<FWidgetTree> Tree = LWidgetFileLibrary::ParseTree(Text, "Hud.widget", Types);
        REQUIRE(Tree.IsError());
        return Tree.GetError().Message;
    };
    CHECK(GetProblem("[[Node]]\nName = \"A\"\nAncor = \"Top\"\n").Contains("'A' has the unknown key 'Ancor'"));
    CHECK(GetProblem("[[Node]]\nName = \"A\"\nParent = \"B\"\n").Contains("parent 'B'"));
    CHECK(GetProblem("[[Node]]\nName = \"A\"\nType = \"Custom\"\nClass = \"Dial\"\n").Contains("class 'Dial'"));
    CHECK(GetProblem("[[Node]]\nAnchor = \"Top\"\n").Contains("widget 1 has no Name"));
}

TEST_CASE("Styles are written as they were read")
{
    const FStringView Text = "[[Style]]\nName = \"Big\"\nFontSize = 40.0\n\n[[Style]]\nName = \"Bar\"\nFill = \"#4FC3F7FF\"\n";
    const TResult<FWidgetStyleSet> Set = LWidgetFileLibrary::ParseStyles(Text, "Game.style");
    REQUIRE(Set.IsOk());
    CHECK(LWidgetFileLibrary::WriteStyles(*Set) == Text);
}

TEST_CASE("Widgets move, copy and go with the widgets in them")
{
    MWidgetTypeRegistry Types;
    Types.Register<WTestDialWidget>();
    FWidgetTree Tree = *LWidgetFileLibrary::ParseTree(Hud, "Hud.widget", Types);

    // The dial goes into the box, so it comes before nothing of its own
    CHECK(LWidgetTreesLibrary::PutIn(Tree, 2, 0) == 2);
    CHECK(Tree.Nodes[2].ParentIndex == 0);
    CHECK(LWidgetTreesLibrary::PutIn(Tree, 0, 2) == 0);
    CHECK(LWidgetTreesLibrary::MoveBy(Tree, 2, -1) == 1);
    CHECK(Tree.Nodes[1].Name == "Dial");

    // The copy has widgets of its own, with names of their own
    const int32 Copy = LWidgetTreesLibrary::Duplicate(Tree, 0);
    CHECK(Copy == 3);
    REQUIRE(Tree.Nodes.Num() == 6);
    CHECK(Tree.Nodes[3].Name == "Box2");
    CHECK(Tree.Nodes[4].Name == "Dial2");
    CHECK(Tree.Nodes[4].ParentIndex == 3);
    CHECK(Tree.Nodes[4].Object.Widget != Tree.Nodes[1].Object.Widget);
    CHECK(static_cast<const WTestDialWidget*>(Tree.Nodes[4].Object.Widget.Get())->Range == 45.0f);

    LWidgetTreesLibrary::Remove(Tree, 0);
    REQUIRE(Tree.Nodes.Num() == 3);
    CHECK(Tree.Nodes[0].Name == "Box2");
    CHECK(Tree.Nodes[2].ParentIndex == 0);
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

/** Where the widgets of Tree go on a screen of its own size, with texts that take no room */
static TArray<FWidgetRect> ArrangeWidgets(const FWidgetTree& Tree, const FWidgetBindings& Bindings)
{
    return LWidgetLayoutLibrary::Arrange(Tree, FVector2(1920.0f, 1080.0f), 1.0f, Bindings, [](int32)
    {
        return FVector2();
    });
}

TEST_CASE("A button that hides gives the focus to the first one that shows")
{
    const MWidgetTypeRegistry Types;
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree("[[Node]]\nName = \"Main\"\nVisible = \"Main\"\n\n"
                                                     "[[Node]]\nName = \"Play\"\nType = \"Button\"\nParent = \"Main\"\n\n"
                                                     "[[Node]]\nName = \"Options\"\nType = \"Button\"\nParent = \"Main\"\n\n"
                                                     "[[Node]]\nName = \"Back\"\nType = \"Button\"\nVisible = \"!Main\"\n\n"
                                                     "[[Node]]\nName = \"Sound\"\nType = \"Button\"\nVisible = \"!Main\"\n",
        "Menu.widget", Types);
    FWidgetBindings Bindings;
    Bindings.Flags.Add("Main", true);
    const TArray<FWidgetRect> Main = ArrangeWidgets(Tree, Bindings);
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Main, -1, 0) == 1);
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Main, 1, 1) == 2);
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Main, 1, -1) == 2);
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Main, 2, 1) == 1);

    // A focus that still shows stays, and the one in the box that hid moves
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Main, 2, 0) == 2);
    Bindings.Flags.Add("Main", false);
    const TArray<FWidgetRect> Options = ArrangeWidgets(Tree, Bindings);
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Options, 2, 0) == 3);
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Options, 4, 0) == 4);

    // No button shows
    TArray<FWidgetRect> Hidden = Options;
    for (FWidgetRect& Rect : Hidden)
    {
        Rect.bShown = false;
    }
    CHECK(LWidgetLayoutLibrary::MoveFocus(Tree, Hidden, 4, 0) == -1);
}

TEST_CASE("Where buttons overlap, the one drawn on top is found")
{
    const MWidgetTypeRegistry Types;
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree("[[Node]]\nName = \"Under\"\nType = \"Button\"\nAnchor = \"Center\"\nSize = [400.0, 200.0]\n\n"
                                                     "[[Node]]\nName = \"Over\"\nType = \"Button\"\nAnchor = \"Center\"\nSize = [100.0, 50.0]\nVisible = \"Asked\"\n",
        "Menu.widget", Types);
    const FVector2 Middle = FVector2(960.0f, 540.0f);
    FWidgetBindings Bindings;
    CHECK(LWidgetLayoutLibrary::FindButton(Tree, ArrangeWidgets(Tree, Bindings), Middle) == 0);
    Bindings.Flags.Add("Asked", true);
    const TArray<FWidgetRect> Rects = ArrangeWidgets(Tree, Bindings);
    CHECK(LWidgetLayoutLibrary::FindButton(Tree, Rects, Middle) == 1);
    CHECK(LWidgetLayoutLibrary::FindButton(Tree, Rects, FVector2(800.0f, 540.0f)) == 0);
    CHECK(LWidgetLayoutLibrary::FindButton(Tree, Rects, FVector2(10.0f, 10.0f)) == -1);
}

TEST_CASE("A click on a button that closes its menu is heard once")
{
    // The frame that draws the click ends, and the game's next update hears it
    FWidgetClick Click;
    Click.Button = "Play";
    Click.Frame = 7;
    CHECK(Click.GetButton(7) == "Play");
    CHECK(Click.GetButton(8) == "Play");

    // The closed menu is not drawn again, also not when it opens much later
    CHECK(Click.GetButton(9).IsEmpty());
    CHECK(Click.GetButton(900).IsEmpty());
}
