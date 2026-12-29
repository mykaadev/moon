#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Objects/MWidgetWords.h"
#include "GameUI/Types/FWidgetValues.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"
#include "WidgetTestTypes.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

static constexpr FStringView Hud = "[Widget]\n\n"
                                   "[[Node]]\nName = \"Play\"\nWhat = { Type = \"ButtonContent\", Text = \"PLAY\" }\n\n"
                                   "[[Node]]\nName = \"Coins\"\nWhat = { Type = \"TextContent\", Text = \"{Coins} {Coins|one:coin|other:coins}\" }\n\n"
                                   "[[Node]]\nName = \"Hint\"\nWhat = { Type = \"TextContent\", Text = \"{Hint}\" }\n";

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

    MKindRegistry Kinds;
    Kinds.Register<FWidgetContent, FTextContent>("TextContent");
    Kinds.Register<FWidgetContent, FButtonContent>("ButtonContent");
    FWidgetTree Tree = *LWidgetFileLibrary::ParseTree(Hud, "Hud.widget");
    MWidgetWords Words;
    const auto Show = [&Tree, &Words, &Localization](FStringView Path)
    {
        FWidgetBindings Bindings;
        Bindings.Texts.Add("Coins", "0");
        Bindings.LocalizedTexts.Add("Hint", MTEXT("Hints.Jump", "Press {Key}").With("Key", "Space"));
        Words.Translate(Tree, Path, Localization);
        const FWidgetValues Values(Bindings, Localization);
        return Words.Fill(0, Values) + ", " + Words.Fill(1, Values) + ", " + Words.Fill(2, Values);
    };
    CHECK(Show("Content/UI/Hud.asset") == "PLAY, 0 coins, Press Space");

    // What is on the screen changes with the language, and the tree does not
    REQUIRE(Settings.SetValue("text.Language", "fr", ESettingLayer::Console).IsOk());
    CHECK(Show("Content/UI/Hud.asset") == "JOUER, 0 pièce, Appuyez sur Space");
    CHECK(LWidgetFileLibrary::WriteTree(Tree) == Hud);

    // A tool that draws the screen sees the texts of the file, and the game draws its language after it
    Words.TakeSource(Tree, Localization);
    CHECK(Words.Fill(0, FWidgetValues(FWidgetBindings(), Localization)) == "PLAY");
    CHECK(Show("Content/UI/Hud.asset").StartsWith("JOUER"));

    // A changed text has no translation yet
    Tree.Nodes[0].What.Find<FButtonContent>()->Text = "START";
    CHECK(Show("Content/UI/Hud.asset").StartsWith("START"));
    Tree.Nodes[0].What.Find<FButtonContent>()->Text = "PLAY";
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
