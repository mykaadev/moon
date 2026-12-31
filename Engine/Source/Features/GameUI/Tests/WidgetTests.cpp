#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Objects/MWidgetLayout.h"
#include "GameUI/Objects/MWidgetWords.h"
#include "GameUI/Types/FWidgetHold.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "WidgetTestTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

static constexpr FStringView Hud = "# The HUD of a test\n\n"
                                   "[Widget]\nHeight = 1080.0\n\n"
                                   "[[Node]]\nName = \"Box\"\nAnchor = \"Center\"\nSize = [200.0, 100.0]\n\n"
                                   "[[Node]]\nName = \"Score\"\nParent = \"Box\"\nWhat = { Type = \"TextContent\", Text = \"SCORE {Score}\" }\n\n"
                                   "[[Node]]\nName = \"Dial\"\nWhat = { Type = \"TestDialContent\", Range = 45.0 }\n";

TEST_CASE("A widget file is written as it was read, with the values of a game's own widget")
{
    MKindRegistry Kinds;
    Kinds.Register<FWidgetContent, FTextContent>("TextContent");
    Kinds.Register<FWidgetContent, FTestDialContent>("TestDialContent");
    const TResult<FWidgetTree> Tree = LWidgetFileLibrary::ParseTree(Hud, "Hud.widget");
    REQUIRE(Tree.IsOk());
    CHECK(Tree->Nodes[2].What.Find<FTestDialContent>()->Range == 45.0f);
    CHECK(Tree->Nodes[1].ParentIndex == 0);
    CHECK(Tree->Nodes[2].Line == 16);
    CHECK(LWidgetFileLibrary::WriteTree(*Tree, "# The HUD of a test\n") == Hud);

    // A type of a module that is not there now stays in the file
    const FStringView Foreign = "[Widget]\n\n[[Node]]\nName = \"Map\"\nWhat = { Type = \"MapOfAnotherModule\", Zoom = 2 }\n";
    const TResult<FWidgetTree> Kept = LWidgetFileLibrary::ParseTree(Foreign, "Map.widget");
    REQUIRE(Kept.IsOk());
    CHECK_FALSE(Kept->Nodes[0].What.GetProblem().IsEmpty());
    CHECK(LWidgetFileLibrary::WriteTree(*Kept) == Foreign);
}

TEST_CASE("A widget reads a component's property by its name")
{
    MComponentRegistry Types;
    Types.Register<CTestHealthComponent>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    MKindRegistry Kinds;
    Kinds.Register<FWidgetContent, FTextContent>("TextContent");
    Kinds.Register<FWidgetContent, FBarContent>("BarContent");
    Kinds.Register<FWidgetContent, FListContent>("ListContent");
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree(
        "[[Node]]\nName = \"A\"\nWhat = { Type = \"TextContent\", Text = \"{TestHealth.Current} of {Lives}\" }\nVisible = \"!TestHealth.bHurt\"\n"
        "[[Node]]\nName = \"B\"\nWhat = { Type = \"BarContent\", Value = \"TestHealth.Current / TestHealth.Max\" }\n"
        "[[Node]]\nName = \"C\"\nWhat = { Type = \"ListContent\", Items = \"TestHealth.Items\" }\n",
        "Hud.widget");
    TArray<FWidgetPath> Paths;
    const TArray<FWidgetBindingName> Names = LWidgetPathsLibrary::GetNames(Tree);
    REQUIRE(Names.Num() == 5);
    for (const FWidgetBindingName& Name : Names)
    {
        const TResult<TOptional<FWidgetPath>> Path = LWidgetPathsLibrary::Parse(Name, Types);
        REQUIRE(Path.IsOk());
        if (Path->IsSet())
        {
            Paths.Add(Path->GetValue());
        }
    }
    CHECK(Paths.Num() == 4);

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
    CHECK(*Bindings.Flags.Find("TestHealth.bHurt"));

    // A list gives each item the properties of its struct
    const TArray<FWidgetBindings>& Items = *Bindings.Lists.Find("TestHealth.Items");
    REQUIRE(Items.Num() == 1);
    CHECK(*Items[0].Texts.Find("Name") == "Rope");
    CHECK(*Items[0].Texts.Find("Count") == "2");
    CHECK(*Items[0].Numbers.Find("Count") == 2.0f);

    const FWidgetBindingName Wrong = FWidgetBindingName("TestHealth.Curent", EWidgetBinding::Text);
    CHECK(LWidgetPathsLibrary::Parse(Wrong, Types).IsError());
}

TEST_CASE("A list shows the widgets in it for each item, and keeps the button with the focus in sight")
{
    MKindRegistry Kinds;
    Kinds.Register<FWidgetContent, FButtonContent>("ButtonContent");
    Kinds.Register<FWidgetContent, FListContent>("ListContent");
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree(
        "[Widget]\nHeight = 100.0\n[[Node]]\nName = \"Bag\"\nSize = [100.0, 50.0]\nVisible = \"Open\"\n"
        "What = { Type = \"ListContent\", Items = \"Items\", Columns = 2, ItemSize = [0.0, 20.0], Gap = [10.0, 5.0] }\n"
        "[[Node]]\nName = \"Take\"\nParent = \"Bag\"\nAnchor = \"Fill\"\nWhat = { Type = \"ButtonContent\", Text = \"{Verb} {Name}\" }\n",
        "Bag.widget");
    FWidgetBindings Given;
    Given.Texts.Add("Verb", "Take");
    Given.Flags.Add("Open", true);
    TArray<FWidgetBindings>& Items = Given.Lists.FindOrAdd("Items");
    for (int32 Index = 0; Index < 7; ++Index)
    {
        Items.Emplace().Texts.Add("Name", FString::Format("{}", Index));
    }
    const SLocalizationSubsystem Localization;
    MWidgetWords Words;
    Words.TakeSource(Tree, Localization);
    MWidgetLayout Layout;
    const auto Arrange = [&]()
    {
        Layout.Arrange(FWidgetLayoutInput(Tree, Words, Given, FWidgetBindings(), Localization, FVector2(400.0f, 200.0f), 2.0f));
        Layout.MoveFocus(0);
    };
    const auto GetFocus = [&Layout]() { return Layout.GetButton(Layout.GetFocused()).GetItem("Bag"); };
    Arrange();
    REQUIRE(Layout.GetPlaces().Num() == 8);
    CHECK(Layout.GetPlaces()[4].Words == "Take 3");
    CHECK(Layout.GetPlaces()[4].Rect.Position == FVector2(110.0f, 50.0f));
    CHECK(Layout.GetPlaces()[4].Rect.Size == FVector2(90.0f, 40.0f));
    CHECK(GetFocus() == 0);

    // Down goes to the next row, and one step back from the first button to the last, which the list scrolls to
    Layout.MoveFocusTowards(FVector2(0.0f, 1.0f));
    CHECK(GetFocus() == 2);
    Layout.Focus("Take", 0);
    Layout.MoveFocus(-1);
    Arrange();
    CHECK(GetFocus() == 6);
    CHECK(Layout.GetPlaces()[7].Rect.Position == FVector2(0.0f, 60.0f));

    // A click finds the item that is there now, and nothing outside of the list
    CHECK(Layout.GetButton(Layout.FindButtonAt(FVector2(150.0f, 20.0f))).GetItem() == 5);
    CHECK(Layout.FindButtonAt(FVector2(20.0f, 120.0f)) == IndexNone);

    // When the last item goes, the one before it has the focus
    Items.SetNum(6);
    Arrange();
    CHECK(GetFocus() == 5);
    Given.Flags.Add("Open", false);
    Arrange();
    CHECK(Layout.GetFocused() == IndexNone);
}

TEST_CASE("A background reaches behind a notch, and what is inside it does not")
{
    MKindRegistry Kinds;
    Kinds.Register<FWidgetContent, FPanelContent>("PanelContent");
    Kinds.Register<FWidgetContent, FStickContent>("StickContent");
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree(
        "[Widget]\nHeight = 100.0\n[[Node]]\nName = \"Back\"\nAnchor = \"Fill\"\n"
        "[[Node]]\nName = \"Walk\"\nParent = \"Back\"\nAnchor = \"BottomLeft\"\nSize = [40.0, 40.0]\nWhat = { Type = \"StickContent\", Action = \"Move\", Reach = 20.0, DeadZone = 0.5 }\n",
        "Touch.widget");
    const SLocalizationSubsystem Localization;
    MWidgetWords Words;
    Words.TakeSource(Tree, Localization);
    MWidgetLayout Layout;
    FWidgetRect Safe;
    Safe.Position = FVector2(30.0f, 0.0f);
    Safe.Size = FVector2(340.0f, 180.0f);
    Layout.Arrange(FWidgetLayoutInput(Tree, Words, FWidgetBindings(), FWidgetBindings(), Localization, FVector2(400.0f, 200.0f), 2.0f, {}, Safe));
    CHECK(Layout.GetPlaces()[0].Rect.Position == FVector2::Zero());
    CHECK(Layout.GetPlaces()[0].Rect.Size == FVector2(400.0f, 200.0f));
    CHECK(Layout.GetPlaces()[1].Rect.Position == FVector2(30.0f, 100.0f));

    // A finger can hold the stick, not the background, and up on the screen is forward
    CHECK(Layout.FindHoldableAt(FVector2(50.0f, 150.0f), true) == 1);
    CHECK(Layout.FindHoldableAt(FVector2(200.0f, 50.0f), true) == IndexNone);
    const FStickContent& Stick = *Tree.Nodes[1].What.Find<FStickContent>();
    FWidgetHold Hold;
    Hold.Rect = Layout.GetPlaces()[1].Rect;
    Hold.Scale = 2.0f;
    Hold.Position = Stick.GetMiddle(Hold.Rect, &Hold) + FVector2(0.0f, -30.0f);
    CHECK(Stick.GetValue(Hold).Equals(FVector2(0.0f, 0.5f)));
    Hold.Position = Stick.GetMiddle(Hold.Rect, &Hold) + FVector2(500.0f, 0.0f);
    CHECK(Stick.GetValue(Hold).Equals(FVector2(1.0f, 0.0f)));
}
