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
