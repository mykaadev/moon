#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"

#include <doctest/doctest.h>

// The texts of a project and a language, without files
class MLanguageJoinTest final
{
public: // Functions
    /** Adds the text Source of Category at each place such as "Status: Hint" of Places, separated by '|' */
    void AddText(FStringView Category, FStringView Source, FStringView Places, FStringView Key = {})
    {
        FProjectText Text;
        Text.Key = FString(Key);
        Text.Id = Key.IsEmpty() ? FText::MakeId(Category, Source) : Text.Key;
        Text.Category = FString(Category);
        Text.Source = FString(Source);
        for (const FString& Each : FString(Places).Split("|"))
        {
            FTextPlace Place;
            const int32 End = Each.Find(": ");
            Place.Owner = End != IndexNone ? Each.Left(End) : Each;
            Place.Property = End != IndexNone ? Each.RightChop(End + 2) : FString();
            Text.Places.Add(Place);
        }
        Texts.Indices.Add(Text.Id, Texts.Texts.Num());
        Texts.Texts.Add(Text);
    }

    /** Adds the translation Text of the words Source */
    void Translate(const FString& Id, FStringView Source, FStringView Text, FStringView Place)
    {
        FLanguageText& Entry = Language.Texts.Emplace();
        Entry.Id = Id;
        Entry.Source = FString(Source);
        Entry.Text = FString(Text);
        Entry.Place = FString(Place);
    }

    /** Brings the translations along; how many moved */
    int32 Move() { return LLanguageJoinLibrary::MoveAlong(Texts, Language).Num(); }

    /** The translation of the text Id with its state; "none" without an entry */
    [[nodiscard]] FString Get(const FString& Id) const
    {
        const FLanguageText* const Entry = Language.Texts.FindByPredicate([&Id](const FLanguageText& Each)
        {
            return Each.Id == Id;
        });
        const FTextStatus Status = LLanguageJoinLibrary::CheckText(*Texts.Find(Id), Entry, Language.Code);
        static constexpr FStringView Names[] = {"translated", "changed", "wrong", "missing"};
        return Entry == nullptr ? FString("none") : FString::Format("{} {}", Entry->Text, Names[static_cast<int32>(Status.State)]);
    }

    FProjectTexts Texts;
    FLanguage Language;
};

/** An id of the category Ui */
static FString MakeId(FStringView Source, FStringView Category = "Ui")
{
    return FText::MakeId(Category, Source);
}

TEST_CASE("A text is translated, changed, wrong or missing")
{
    FProjectText Text;
    Text.Source = "{Count} coins";
    FLanguageText Entry;
    const auto GetState = [&Text, &Entry]()
    {
        return LLanguageJoinLibrary::CheckText(Text, &Entry, "fr").State;
    };
    CHECK(LLanguageJoinLibrary::CheckText(Text, nullptr, "fr").State == ETextState::Missing);
    CHECK(GetState() == ETextState::Missing);
    Entry.Text = "{Count} pieces";
    CHECK(GetState() == ETextState::Translated);
    Entry.Source = "{Count} coins";
    CHECK(GetState() == ETextState::Translated);
    Entry.Text = "pieces";
    CHECK(GetState() == ETextState::Wrong);

    // Players see the source text of a changed one, whatever is wrong with it
    Entry.Source = "{Count} coin";
    CHECK(GetState() == ETextState::Changed);
    const FTextStatus Status = LLanguageJoinLibrary::CheckText(Text, &Entry, "fr");
    CHECK(Status.OldSource == "{Count} coin");
    CHECK(Status.Mistakes.Num() == 1);

    // Nobody translates what has no words
    Text.Source = "{Score} / 10";
    CHECK(LLanguageJoinLibrary::CheckText(Text, nullptr, "fr").State == ETextState::Translated);
}

TEST_CASE("A translation follows its text to another name of the screen")
{
    MLanguageJoinTest Test;
    Test.AddText("Info", "Play", "Info: Start");
    Test.Translate(MakeId("Play", "Status"), "Play", "Jouer", "Status: Start");
    CHECK(Test.Move() == 1);
    CHECK(Test.Get(MakeId("Play", "Info")) == "Jouer translated");
    REQUIRE(Test.Language.Texts.Num() == 1);
    CHECK(Test.Language.Texts[0].Place == "Info: Start");
    CHECK(Test.Move() == 0);
}

TEST_CASE("Translations follow their texts to another name of the category, each to its own place")
{
    MLanguageJoinTest Test;
    Test.AddText("Menus.Start", "Play", "Start: Play");
    Test.AddText("Menus.Pause", "Play", "Pause: Play");
    Test.Translate(MakeId("Play", "Pause"), "Play", "Reprendre", "Pause: Play");
    Test.Translate(MakeId("Play", "Start"), "Play", "Jouer", "Start: Play");
    CHECK(Test.Move() == 2);
    CHECK(Test.Get(MakeId("Play", "Menus.Start")) == "Jouer translated");
    CHECK(Test.Get(MakeId("Play", "Menus.Pause")) == "Reprendre translated");
    CHECK(Test.Language.Texts.Num() == 2);
}

TEST_CASE("Two keys with the same words in one file each keep their own translation")
{
    // The entries are sorted by id, and the texts are in the order of the code
    MLanguageJoinTest Test;
    Test.AddText("Menu", "Open", "Game.cpp", "Menu.ShopOpen");
    Test.AddText("Menu", "Open", "Game.cpp", "Menu.DoorOpen");
    Test.Translate("Hud.DoorOpen", "Open", "Ouverte", "Game.cpp");
    Test.Translate("Hud.ShopOpen", "Open", "Ouvert", "Game.cpp");
    CHECK(Test.Move() == 2);
    CHECK(Test.Get("Menu.ShopOpen") == "Ouvert translated");
    CHECK(Test.Get("Menu.DoorOpen") == "Ouverte translated");
    CHECK(Test.Language.Texts.Num() == 2);

    // One key is gone, and the other one has a new category, or a new name in its category
    MLanguageJoinTest Gone;
    Gone.AddText("Menu", "Open", "Game.cpp", "Menu.ShopOpen");
    Gone.AddText("Doors", "Open", "Game.cpp", "Doors.Front");
    Gone.Translate("Doors.Gate", "Open", "Ouvrir", "Game.cpp");
    Gone.Translate("Hud.DoorOpen", "Open", "Ouverte", "Game.cpp");
    Gone.Translate("Hud.ShopOpen", "Open", "Ouvert", "Game.cpp");
    CHECK(Gone.Move() == 2);
    CHECK(Gone.Get("Menu.ShopOpen") == "Ouvert translated");
    CHECK(Gone.Get("Doors.Front") == "Ouvrir translated");
}

TEST_CASE("A text takes no translation when nobody can tell which of several is its own")
{
    MLanguageJoinTest Test;
    Test.AddText("Menu", "Open", "Game.cpp", "Menu.Buy");
    Test.AddText("Menu", "Open", "Game.cpp", "Menu.Gate");
    Test.Translate("Hud.DoorOpen", "Open", "Ouverte", "Game.cpp");
    Test.Translate("Hud.ShopOpen", "Open", "Ouvert", "Game.cpp");
    CHECK(Test.Move() == 0);
    CHECK(Test.Get("Menu.Buy") == "none");
    CHECK(Test.Get("Menu.Gate") == "none");
    CHECK(LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {}, "en").Unused.Num() == 2);

    // It makes no difference which one when they say the same
    Test.Language.Texts[0].Text = "Ouvert";
    CHECK(Test.Move() == 2);
    CHECK(Test.Get("Menu.Buy") == "Ouvert translated");
    CHECK(Test.Get("Menu.Gate") == "Ouvert translated");
}

TEST_CASE("Texts that shared one translation and have a category each now all keep it")
{
    MLanguageJoinTest Test;
    Test.AddText("Main", "Back", "Main: Back");
    Test.AddText("Pause", "Back", "Pause: Back");
    Test.Translate(MakeId("Back", "Menu"), "Back", "Retour", "Main: Back");
    CHECK(Test.Move() == 2);
    CHECK(Test.Get(MakeId("Back", "Main")) == "Retour translated");
    CHECK(Test.Get(MakeId("Back", "Pause")) == "Retour translated");
    REQUIRE(Test.Language.Texts.Num() == 2);
    CHECK(Test.Language.Texts[1].Place == "Pause: Back");

    // A new key with other words after its category is a text of its own
    MLanguageJoinTest Key;
    Key.AddText("Menu", "Open", "Game.cpp", "Menu.ShopOpen");
    Key.AddText("Menu", "Open", "Game.cpp", "Menu.CrateOpen");
    Key.Translate("Hud.ShopOpen", "Open", "Ouvert", "Game.cpp");
    CHECK(Key.Move() == 1);
    CHECK(Key.Get("Menu.ShopOpen") == "Ouvert translated");
    CHECK(Key.Get("Menu.CrateOpen") == "none");
}

TEST_CASE("A text whose words changed takes its translation along by its place")
{
    MLanguageJoinTest Test;
    Test.AddText("Ui", "Start", "Menu: Play");
    Test.Translate(MakeId("Play"), "Play", "Jouer", "Menu: Play");
    CHECK(Test.Move() == 1);
    CHECK(Test.Get(MakeId("Start")) == "Jouer changed");
    CHECK(Test.Language.Texts.Num() == 1);
    CHECK(Test.Language.Texts[0].Source == "Play");

    // Without the words it was made from, nobody could see that it changed
    MLanguageJoinTest Plain;
    Plain.AddText("Ui", "Start", "Menu: Play");
    Plain.Translate(MakeId("Play"), "", "Jouer", "Menu: Play");
    CHECK(Plain.Move() == 0);
    CHECK(Plain.Get(MakeId("Start")) == "none");
}

TEST_CASE("The same words win over the same place")
{
    MLanguageJoinTest Test;
    Test.AddText("Ui", "Stop", "Menu: A");
    Test.AddText("New", "Play", "Menu: B");
    Test.Translate(MakeId("Play"), "Play", "Jouer", "Menu: A");
    CHECK(Test.Move() == 1);
    CHECK(Test.Get(MakeId("Play", "New")) == "Jouer translated");
    CHECK(Test.Get(MakeId("Stop")) == "none");
}

TEST_CASE("A translation that another place still uses is copied")
{
    MLanguageJoinTest Test;
    Test.AddText("Ui", "Play", "Pause: Play");
    Test.AddText("Ui", "Start", "Menu: Play");
    Test.Translate(MakeId("Play"), "Play", "Jouer", "Menu: Play");
    CHECK(Test.Move() == 1);
    CHECK(Test.Get(MakeId("Play")) == "Jouer translated");
    CHECK(Test.Get(MakeId("Start")) == "Jouer changed");
    CHECK(Test.Language.Texts.FindByPredicate([](const FLanguageText& Entry) { return Entry.Id == MakeId("Play"); })->Place == "Pause: Play");
}

TEST_CASE("A new element in a list takes nothing from the ones that moved on")
{
    MLanguageJoinTest Test;
    Test.AddText("Ui", "New", "Crystal: Names[0]");
    Test.AddText("Ui", "Gem", "Crystal: Names[1]");
    Test.AddText("Ui", "Stone", "Crystal: Names[2]");
    Test.Translate(MakeId("Gem"), "Gem", "Gemme", "Crystal: Names[0]");
    Test.Translate(MakeId("Stone"), "Stone", "Pierre", "Crystal: Names[1]");
    CHECK(Test.Move() == 0);
    CHECK(Test.Get(MakeId("New")) == "none");
    CHECK(Test.Get(MakeId("Gem")) == "Gemme translated");
    CHECK(Test.Language.Texts[1].Place == "Crystal: Names[2]");

    // An element with other words takes the translation of its index
    MLanguageJoinTest Other;
    Other.AddText("Ui", "Gem", "Crystal: Names[0]");
    Other.AddText("Ui", "Rock", "Crystal: Names[1]");
    Other.Translate(MakeId("Gem"), "Gem", "Gemme", "Crystal: Names[0]");
    Other.Translate(MakeId("Stone"), "Stone", "Pierre", "Crystal: Names[1]");
    CHECK(Other.Move() == 1);
    CHECK(Other.Get(MakeId("Rock")) == "Pierre changed");
}

TEST_CASE("A key keeps its translation when its words change, and gets none by its file")
{
    MLanguageJoinTest Test;
    Test.AddText("Hud", "You have won", "Game.cpp", "Hud.Won");
    Test.AddText("Hud", "Draw", "Game.cpp", "Hud.Draw");
    Test.AddText("Hud", "Again", "Game.cpp", "Hud.Again");
    Test.Translate("Hud.Won", "You won", "Gagne", "Game.cpp");
    Test.Translate("Hud.Lost", "You lost", "Perdu", "Game.cpp");
    Test.Translate("Hud.Retry", "Again", "Encore", "Game.cpp");
    CHECK(Test.Move() == 1);
    CHECK(Test.Get("Hud.Won") == "Gagne changed");
    CHECK(Test.Get("Hud.Draw") == "none");
    CHECK(Test.Get("Hud.Again") == "Encore translated");
    const FLanguageStatus Status = LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {}, "en");
    REQUIRE(Status.Unused.Num() == 1);
    CHECK(Status.Unused[0].Id == "Hud.Lost");
}

TEST_CASE("An empty entry does not keep the translation away, and is replaced")
{
    MLanguageJoinTest Test;
    Test.AddText("Info", "Play", "Info: Start");
    Test.Translate(MakeId("Play", "Info"), "Play", "", "Info: Start");
    Test.Translate(MakeId("Play", "Status"), "Play", "Jouer", "Status: Start");
    CHECK(Test.Move() == 1);
    CHECK(Test.Language.Texts.Num() == 1);
    CHECK(Test.Get(MakeId("Play", "Info")) == "Jouer translated");
}

TEST_CASE("What a damaged file or a module that is off may use is not called unused")
{
    MLanguageJoinTest Test;
    FTextProblem& Damaged = Test.Texts.Problems.Emplace();
    Damaged.bUnread = true;
    Damaged.Place.Owner = "Shop";
    Damaged.Place.Asset = FAssetId::New();
    FUnknownText& Unknown = Test.Texts.Unknown.Emplace();
    Unknown.Words = "Seat";
    Unknown.Place.Owner = "Arena";
    Test.Texts.Types.Add("Item");
    Test.Translate(MakeId("Buy"), "Buy", "Acheter", "Shop: Buy");
    Test.Translate(MakeId("Seat"), "Seat", "Siege", "Train: Seat.Name");
    Test.Translate(MakeId("Boat"), "Boat", "Bateau", "C++: Boat.Name");
    Test.Translate(MakeId("Thing"), "Thing", "Chose", "C++: Item.Title");
    Test.Translate(MakeId("Old"), "Old", "Vieux", "Menu: Old");
    Test.Translate("Hud.Old", "Old", "Vieux", "Game.cpp");
    const auto GetIds = [](const TArray<FLanguageText>& Entries)
    {
        TArray<FString> Words;
        for (const FLanguageText& Entry : Entries)
        {
            Words.Add(Entry.Text);
        }
        return FString::Join(Words, " ");
    };
    FLanguageStatus Status = LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {}, "en");
    CHECK(GetIds(Status.Unsure) == "Acheter Siege Bateau");
    CHECK(GetIds(Status.Unused) == "Chose Vieux Vieux");

    // A mark in code that nobody can read may have any key
    FTextProblem& Mark = Test.Texts.Problems.Emplace();
    Mark.bUnread = true;
    Mark.Place.Owner = "Other.cpp";
    Status = LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {}, "en");
    CHECK(GetIds(Status.Unused) == "Chose Vieux");

    // It is copied to a text with the same words, and stays
    Test.AddText("New", "Buy", "Market: Buy");
    CHECK(Test.Move() == 1);
    CHECK(Test.Language.Texts.Num() == 7);
    CHECK(Test.Get(MakeId("Buy", "New")) == "Acheter translated");
}

TEST_CASE("A damaged file loses no translation whose written place is in another file")
{
    // Buy stood in Menu and in Shop. Shop cannot be read, and the button in Menu has other words now
    MLanguageJoinTest Test;
    FTextProblem& Damaged = Test.Texts.Problems.Emplace();
    Damaged.bUnread = true;
    Damaged.Place.Owner = "Shop";
    Damaged.Place.File = "Content/Shop.asset";
    Test.AddText("Ui", "Purchase", "Menu: Buy");
    Test.Translate(MakeId("Buy"), "Buy", "Acheter", "Menu: Buy");
    Test.Translate(MakeId("Sell"), "Sell", "Vendre", "Shop: Sell");
    CHECK(Test.Move() == 1);
    CHECK(Test.Get(MakeId("Purchase")) == "Acheter changed");
    CHECK(Test.Language.Texts.Num() == 3);

    // The head of the file is damaged, so its problem has no asset
    CHECK(LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {}, "en").Unsure.Num() == 1);

    // Shop is mended
    Test.Texts.Problems.Clear();
    Test.AddText("Ui", "Buy", "Shop: Buy");
    CHECK(Test.Move() == 0);
    CHECK(Test.Get(MakeId("Buy")) == "Acheter translated");
}

TEST_CASE("A language counts what players see from its parent")
{
    MLanguageJoinTest Test;
    Test.AddText("Ui", "Bus", "Menu: Bus");
    Test.AddText("Ui", "Play", "Menu: Play");
    Test.AddText("Ui", "{Count} coins", "Menu: Coins");
    Test.AddText("Ui", "Stop", "Menu: Stop");
    Test.AddText("Ui", "New", "Menu: New");
    Test.Language.Code = "pt-BR";
    Test.Translate(MakeId("Bus"), "Bus", "Onibus", "Menu: Bus");
    Test.Translate(MakeId("Stop"), "Halt", "Pare", "Menu: Stop");
    MLanguageJoinTest Parent;
    Parent.Language.Code = "PT";
    Parent.Translate(MakeId("Bus"), "Bus", "Autocarro", "Menu: Bus");
    Parent.Translate(MakeId("Play"), "Play", "Jogar", "Menu: Play");
    Parent.Translate(MakeId("{Count} coins"), "{Count} coins", "moedas", "Menu: Coins");
    Parent.Translate(MakeId("Stop"), "Stop", "Parar", "Menu: Stop");
    Parent.Translate(MakeId("New"), "Newer", "Novo", "Menu: New");
    const FLanguageStatus Status = LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {Test.Language, Parent.Language}, "en");
    TArray<FString> Lines;
    for (const FTextStatus& Each : Status.Texts)
    {
        Lines.Add(FString::Format("{}:{}:{}", Each.Words, Each.Language, static_cast<int32>(Each.State)));
    }
    CHECK(FString::Join(Lines, " ") == "Onibus:pt-BR:0 Jogar:PT:0 moedas:PT:2 Parar:PT:0 ::3");

    // Without the file of the parent players see the source text, and the parent takes nothing from its child
    CHECK(LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {Test.Language}, "en").Coverage[0].Translated == 1);
    CHECK(LLanguageJoinLibrary::Check(Test.Texts, Parent.Language, {Test.Language, Parent.Language}, "en").Coverage[0].Translated == 3);

    // The source text is in the parent itself
    const FLanguageStatus Source = LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {Test.Language}, "pt");
    CHECK(Source.Coverage[0].GetPercent() == 100);
    CHECK(Source.Texts[0].Words == "Onibus");
    CHECK(Source.Texts[1].Words == "Play");
}

TEST_CASE("Coverage counts each category with those inside it")
{
    MLanguageJoinTest Test;
    Test.AddText("Items.Names", "Gem", "A: 1");
    Test.AddText("Items.Names", "Stone", "A: 2");
    Test.AddText("Items", "Bag", "A: 3");
    Test.AddText("Items-Old", "Box", "A: 4");
    Test.AddText("Hud", "{Score}", "A: 5");
    Test.Translate(MakeId("Gem", "Items.Names"), "Gem", "Gemme", "A: 1");
    Test.Translate(MakeId("Bag", "Items"), "Bags", "Sac", "A: 3");
    const FLanguageStatus Status = LLanguageJoinLibrary::Check(Test.Texts, Test.Language, {}, "en");
    TArray<FString> Lines;
    for (const FTextCoverage& Each : Status.Coverage)
    {
        Lines.Add(FString::Format("{}:{}/{}/{}/{}/{}", Each.Category, Each.Texts, Each.Translated, Each.Changed, Each.Wrong, Each.Missing));
    }
    CHECK(FString::Join(Lines, " ") == ":5/2/1/0/2 Hud:1/1/0/0/0 Items:3/1/1/0/1 Items.Names:2/1/0/0/1 Items-Old:1/0/0/0/1");
    CHECK(Status.Coverage[0].GetPercent() == 40);
    CHECK(FTextCoverage().GetPercent() == 100);

    // A project without texts has nothing left to do
    CHECK(LLanguageJoinLibrary::Check(FProjectTexts(), FLanguage(), {}, "en").Coverage.Num() == 1);
}
