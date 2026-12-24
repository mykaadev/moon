#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetLayout.h"
#include "GameUI/Library/FWidgetPaths.h"
#include "GameUI/Library/FWidgetTrees.h"
#include "GameUI/MWidgetTypes.h"
#include "GameUI/MWidgetWords.h"
#include "Localization/Data/FTextSettings.h"
#include "Localization/FLocalizationAssetTypes.h"
#include "Localization/MLocalization.h"
#include "Settings/MSettings.h"
#include "WidgetTestTypes.h"
#include "World/MSession.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

static constexpr FStringView Hud = "[Widget]\n\n"
                                   "[[Node]]\nName = \"Play\"\nType = \"Button\"\nText = \"PLAY\"\n\n"
                                   "[[Node]]\nName = \"Coins\"\nType = \"Text\"\nText = \"{Coins} {Coins|one:coin|other:coins}\"\n\n"
                                   "[[Node]]\nName = \"Hint\"\nType = \"Text\"\nText = \"{Hint}\"\n";

TEST_CASE("Widgets show the language of the player, and their file keeps the source texts")
{
    // A game with a French file for the screen Hud and for one text of its code
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonWidgetWordsTest-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    const auto MakeEntry = [](FStringView Id, FStringView Text)
    {
        return FString::Format("\n[Texts.\"{}\"]\nText = \"{}\"\n", Id, Text);
    };
    const FString French = FString("[Language]\nCode = \"fr\"\n") + MakeEntry(FText::MakeId("Hud", "PLAY"), "JOUER")
        + MakeEntry(FText::MakeId("Hud", "{Coins} {Coins|one:coin|other:coins}"), "{Coins} {Coins|one:pièce|other:pièces}")
        + MakeEntry("Hints.Jump", "Appuyez sur {Key}");
    REQUIRE(FAssetFile::Create(FAssetFile::GetPath(Directory, "French"), "Language", French).IsOk());
    MAssetTypes AssetTypes;
    FLocalizationAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MSettings Settings;
    (void)Settings.Register<FTextSettings>();
    REQUIRE(Settings.SetValue("text.Language", "en", ESettingLayer::Console).IsOk());
    MSession Session;
    Session.Seed(*Registry);
    Session.Seed(Settings);
    const MLocalization& Localization = Session.AddSubsystem<MLocalization>(EFramePhase::BeforeRender);
    Session.Start();

    const MWidgetTypes Types;
    FWidgetTree Tree = *FWidgetFile::ParseTree(Hud, "Hud.widget", Types);
    MWidgetWords Words;
    const auto Show = [&Tree, &Words, &Localization](FStringView Path)
    {
        FWidgetBindings Bindings;
        Bindings.Texts.Add("Coins", "0");
        Bindings.LocalizedTexts.Add("Hint", MTEXT("Hints.Jump", "Press {Key}").With("Key", "Space"));
        Words.Translate(Tree, Path, Localization);
        Words.AddLocalizedTexts(Bindings, Localization);
        Words.Fill(Bindings);
        return Words.GetShown(0) + ", " + Words.GetShown(1) + ", " + Words.GetShown(2);
    };
    CHECK(Show("Content/UI/Hud.asset") == "PLAY, 0 coins, Press Space");

    // What is on the screen changes with the language, and the tree does not
    REQUIRE(Settings.SetValue("text.Language", "fr", ESettingLayer::Console).IsOk());
    CHECK(Show("Content/UI/Hud.asset") == "JOUER, 0 pièce, Appuyez sur Space");
    CHECK(FWidgetFile::WriteTree(Tree) == Hud);

    // A tool that draws the screen sees the texts of the file, and the game draws its language after it
    Words.TakeSource(Tree, Localization);
    Words.Fill(FWidgetBindings());
    CHECK(Words.GetShown(0) == "PLAY");
    CHECK(Show("Content/UI/Hud.asset").StartsWith("JOUER"));

    // A changed text has no translation yet
    Tree.Nodes[0].Text = "START";
    CHECK(Show("Content/UI/Hud.asset").StartsWith("START"));
    Tree.Nodes[0].Text = "PLAY";
    CHECK(Show("Content/UI/Hud.asset").StartsWith("JOUER"));

    // Languages find a text by its category too, which the file gives or its name
    Tree.Category = "Menu.Pause";
    CHECK(Show("Content/UI/Hud.asset").StartsWith("PLAY"));
    Tree.Category = "Hud";
    CHECK(Show("Content/UI/Info.asset").StartsWith("JOUER"));
    Tree.Category.Clear();
    CHECK(Show("Content/UI/Info.asset").StartsWith("PLAY"));
    Session.Stop();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("The words of a screen have the category that it gives, or the name of its file")
{
    const MWidgetTypes Types;
    CHECK(FWidgetTrees::GetCategory(*FWidgetFile::ParseTree(Hud, "Hud.widget", Types), "C:/Game/Content/UI/Hud.asset") == "Hud");
    const FWidgetTree Pause = *FWidgetFile::ParseTree("[Widget]\nCategory = \"Menu.Pause\"\n", "Pause.widget", Types);
    CHECK(FWidgetTrees::GetCategory(Pause, "C:/Game/Content/UI/Pause.asset") == "Menu.Pause");
}

TEST_CASE("A choice in a widget is made by a bound text, and by the property of a component")
{
    FWidgetBindings Bindings;
    Bindings.Texts.Add("Health.Current", "1");
    CHECK(FWidgetLayout::ResolveText("{Health.Current} {Health.Current|one:life|other:lives}", "en", Bindings) == "1 life");
    CHECK(FWidgetLayout::ResolveText("SCORE {Score}", "en", Bindings) == "SCORE {Score}");

    const MWidgetTypes Types;
    const FWidgetTree Tree = *FWidgetFile::ParseTree("[[Node]]\nName = \"A\"\nType = \"Text\"\nText = \"{Health.Current|one:life|other:lives}\"\n", "A.widget", Types);
    const TArray<FWidgetBindingName> Names = FWidgetPaths::GetNames(Tree);
    REQUIRE(Names.Num() == 1);
    CHECK(Names[0].Name == "Health.Current");
}

TEST_CASE("A widget shows a component's words for players as a text to translate")
{
    MComponentRegistry Types;
    Types.Register<FTestShopComponent>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    World->CreateEntity("Shop").AddComponent<FTestShopComponent>();
    TArray<FWidgetPath> Paths;
    for (const FStringView Name : {"TestShop.Title", "TestShop.Code"})
    {
        Paths.Add(FWidgetPaths::Parse(FWidgetBindingName(FString(Name), EWidgetBinding::Text), Types)->GetValue());
    }
    FWidgetBindings Bindings;
    FWidgetPaths::AddValues(Paths, *World, Bindings);
    const FText* const Title = Bindings.LocalizedTexts.Find("TestShop.Title");
    REQUIRE(Title != nullptr);
    CHECK(Title->GetId() == FText::MakeId("Shops", "Bakery"));
    CHECK_FALSE(Bindings.Texts.Contains("TestShop.Title"));
    CHECK(*Bindings.Texts.Find("TestShop.Code") == "B1");
    CHECK_FALSE(Bindings.LocalizedTexts.Contains("TestShop.Code"));

    // What the game bound to the name itself stays
    FWidgetBindings Own;
    Own.Texts.Add("TestShop.Title", "Mine");
    FWidgetPaths::AddValues(Paths, *World, Own);
    CHECK(*Own.Texts.Find("TestShop.Title") == "Mine");
    CHECK(Own.LocalizedTexts.IsEmpty());
}

TEST_CASE("The tables of a widget file that can hold words are those of texts, buttons and a game's own widgets")
{
    MWidgetTypes Types;
    Types.Register<MTestDial>();
    CHECK(Types.FindStruct("TestDial") == &FReflection::GetStruct<MTestDial>());
    CHECK(Types.FindStruct("Gone") == nullptr);
    CHECK(Types.GetStructs().Num() == 1);
    const TResult<FTomlNode> Root = FTomlNode::Parse("[Widget]\n\n[[Node]]\nName = \"Box\"\n\n"
                                                     "[[Node]]\nName = \"Title\"\nType = \"Text\"\nText = \"Hello\"\n\n"
                                                     "[[Node]]\nName = \"Speed\"\nType = \"Custom\"\nClass = \"TestDial\"\nValues = { Label = \"Fast\" }\n\n"
                                                     "[[Node]]\nName = \"Old\"\nType = \"Custom\"\nClass = \"Gone\"\nValues = { Label = \"Slow\" }\n");
    REQUIRE(Root.IsOk());
    const TResult<TArray<FAssetTable>> Tables = FWidgetFile::GetTables(*Root, "C:/Game/Content/UI/Hud.asset", Types);
    REQUIRE(Tables.IsOk());
    REQUIRE(Tables->Num() == 3);
    CHECK((*Tables)[0].Name == "Title");
    CHECK((*Tables)[0].Struct == &FReflection::GetStruct<FWidgetNode>());
    CHECK((*Tables)[0].Category == "Hud");
    CHECK((*Tables)[0].MainProperty == "Text");
    CHECK((*Tables)[1].Struct == &FReflection::GetStruct<MTestDial>());
    CHECK((*Tables)[1].Table["Label"].GetString().Get(FString()) == "Fast");
    CHECK((*Tables)[1].Category.IsEmpty());
    CHECK((*Tables)[2].Struct == nullptr);
    CHECK(FWidgetFile::GetTables(*FTomlNode::Parse("[[Node]]\nName = \"A\"\nType = \"Wrong\"\n"), "A.asset", Types).IsError());

    // The file can name another category
    const TResult<FTomlNode> Named = FTomlNode::Parse("[Widget]\nCategory = \"Menus.Start\"\n\n[[Node]]\nName = \"Play\"\nType = \"Button\"\nText = \"Play\"\n");
    REQUIRE(Named.IsOk());
    CHECK((*FWidgetFile::GetTables(*Named, "C:/Game/Content/UI/Hud.asset", Types))[0].Category == "Menus.Start");
}
