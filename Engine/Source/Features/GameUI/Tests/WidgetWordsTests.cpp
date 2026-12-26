#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetPathsLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Objects/MWidgetWords.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"
#include "WidgetTestTypes.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

static constexpr FStringView Hud = "[Widget]\n\n"
                                   "[[Node]]\nName = \"Play\"\nType = \"Button\"\nText = \"PLAY\"\n\n"
                                   "[[Node]]\nName = \"Coins\"\nType = \"Text\"\nText = \"{Coins} {Coins|one:coin|other:coins}\"\n\n"
                                   "[[Node]]\nName = \"Hint\"\nType = \"Text\"\nText = \"{Hint}\"\n";

TEST_CASE("Widgets show the language of the player, and their file keeps the source texts")
{
    // A game with a French file for the screen Hud and for one text of its code
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonWidgetWordsTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    const auto MakeEntry = [](FStringView Id, FStringView Text)
    {
        return FString::Format("\n[Texts.\"{}\"]\nText = \"{}\"\n", Id, Text);
    };
    const FString French = FString("[Language]\nCode = \"fr\"\n") + MakeEntry(FText::MakeId("Hud", "PLAY"), "JOUER")
        + MakeEntry(FText::MakeId("Hud", "{Coins} {Coins|one:coin|other:coins}"), "{Coins} {Coins|one:pièce|other:pièces}")
        + MakeEntry("Hints.Jump", "Appuyez sur {Key}");
    REQUIRE(LAssetFileLibrary::Create(LAssetFileLibrary::GetPath(Directory, "French"), "Language", French).IsOk());
    MAssetTypeRegistry AssetTypes;
    FLocalizationAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    MSettingRegistry Settings;
    (void)Settings.Register<FTextSettings>();
    REQUIRE(Settings.SetValue("text.Language", "en", ESettingLayer::Console).IsOk());
    MSession Session;
    Session.Seed(*Registry);
    Session.Seed(Settings);
    const SLocalizationSubsystem& Localization = Session.AddSubsystem<SLocalizationSubsystem>(EFramePhase::BeforeRender);
    Session.Start();

    const MWidgetTypeRegistry Types;
    FWidgetTree Tree = *LWidgetFileLibrary::ParseTree(Hud, "Hud.widget", Types);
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
    CHECK(LWidgetFileLibrary::WriteTree(Tree) == Hud);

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
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("The words of a screen have the category that it gives, or the name of its file")
{
    const MWidgetTypeRegistry Types;
    CHECK(LWidgetTreesLibrary::GetCategory(*LWidgetFileLibrary::ParseTree(Hud, "Hud.widget", Types), "C:/Game/Content/UI/Hud.asset") == "Hud");
    const FWidgetTree Pause = *LWidgetFileLibrary::ParseTree("[Widget]\nCategory = \"Menu.Pause\"\n", "Pause.widget", Types);
    CHECK(LWidgetTreesLibrary::GetCategory(Pause, "C:/Game/Content/UI/Pause.asset") == "Menu.Pause");
}

TEST_CASE("A choice in a widget is made by a bound text, and by the property of a component")
{
    FWidgetBindings Bindings;
    Bindings.Texts.Add("Health.Current", "1");
    CHECK(LWidgetLayoutLibrary::ResolveText("{Health.Current} {Health.Current|one:life|other:lives}", "en", Bindings) == "1 life");
    CHECK(LWidgetLayoutLibrary::ResolveText("SCORE {Score}", "en", Bindings) == "SCORE {Score}");

    const MWidgetTypeRegistry Types;
    const FWidgetTree Tree = *LWidgetFileLibrary::ParseTree("[[Node]]\nName = \"A\"\nType = \"Text\"\nText = \"{Health.Current|one:life|other:lives}\"\n", "A.widget", Types);
    const TArray<FWidgetBindingName> Names = LWidgetPathsLibrary::GetNames(Tree);
    REQUIRE(Names.Num() == 1);
    CHECK(Names[0].Name == "Health.Current");
}

TEST_CASE("A widget shows a component's words for players as a text to translate")
{
    MComponentRegistry Types;
    Types.Register<CTestShopComponent>();
    const TUniquePtr<MWorld> World = MWorld::Create(&Types);
    World->CreateEntity("Shop").AddComponent<CTestShopComponent>();
    TArray<FWidgetPath> Paths;
    for (const FStringView Name : {"TestShop.Title", "TestShop.Code"})
    {
        Paths.Add(LWidgetPathsLibrary::Parse(FWidgetBindingName(FString(Name), EWidgetBinding::Text), Types)->GetValue());
    }
    FWidgetBindings Bindings;
    LWidgetPathsLibrary::AddValues(Paths, *World, Bindings);
    const FText* const Title = Bindings.LocalizedTexts.Find("TestShop.Title");
    REQUIRE(Title != nullptr);
    CHECK(Title->GetId() == FText::MakeId("Shops", "Bakery"));
    CHECK_FALSE(Bindings.Texts.Contains("TestShop.Title"));
    CHECK(*Bindings.Texts.Find("TestShop.Code") == "B1");
    CHECK_FALSE(Bindings.LocalizedTexts.Contains("TestShop.Code"));

    // What the game bound to the name itself stays
    FWidgetBindings Own;
    Own.Texts.Add("TestShop.Title", "Mine");
    LWidgetPathsLibrary::AddValues(Paths, *World, Own);
    CHECK(*Own.Texts.Find("TestShop.Title") == "Mine");
    CHECK(Own.LocalizedTexts.IsEmpty());
}

TEST_CASE("The tables of a widget file that can hold words are those of texts, buttons and a game's own widgets")
{
    MWidgetTypeRegistry Types;
    Types.Register<WTestDialWidget>();
    CHECK(Types.FindStruct("TestDial") == &LReflectionLibrary::GetStruct<WTestDialWidget>());
    CHECK(Types.FindStruct("Gone") == nullptr);
    CHECK(Types.GetStructs().Num() == 1);
    const TResult<FTomlNode> Root = FTomlNode::Parse("[Widget]\n\n[[Node]]\nName = \"Box\"\n\n"
                                                     "[[Node]]\nName = \"Title\"\nType = \"Text\"\nText = \"Hello\"\n\n"
                                                     "[[Node]]\nName = \"Speed\"\nType = \"Custom\"\nClass = \"TestDial\"\nValues = { Label = \"Fast\" }\n\n"
                                                     "[[Node]]\nName = \"Old\"\nType = \"Custom\"\nClass = \"Gone\"\nValues = { Label = \"Slow\" }\n");
    REQUIRE(Root.IsOk());
    const TResult<TArray<FAssetTable>> Tables = LWidgetFileLibrary::GetTables(*Root, "C:/Game/Content/UI/Hud.asset", Types);
    REQUIRE(Tables.IsOk());
    REQUIRE(Tables->Num() == 3);
    CHECK((*Tables)[0].Name == "Title");
    CHECK((*Tables)[0].Struct == &LReflectionLibrary::GetStruct<FWidgetNode>());
    CHECK((*Tables)[0].Category == "Hud");
    CHECK((*Tables)[0].MainProperty == "Text");
    CHECK((*Tables)[1].Struct == &LReflectionLibrary::GetStruct<WTestDialWidget>());
    CHECK((*Tables)[1].Table["Label"].GetString().Get(FString()) == "Fast");
    CHECK((*Tables)[1].Category.IsEmpty());
    CHECK((*Tables)[2].Struct == nullptr);
    CHECK(LWidgetFileLibrary::GetTables(*FTomlNode::Parse("[[Node]]\nName = \"A\"\nType = \"Wrong\"\n"), "A.asset", Types).IsError());

    // The file can name another category
    const TResult<FTomlNode> Named = FTomlNode::Parse("[Widget]\nCategory = \"Menus.Start\"\n\n[[Node]]\nName = \"Play\"\nType = \"Button\"\nText = \"Play\"\n");
    REQUIRE(Named.IsOk());
    CHECK((*LWidgetFileLibrary::GetTables(*Named, "C:/Game/Content/UI/Hud.asset", Types))[0].Category == "Menus.Start");
}
