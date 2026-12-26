#include "LocalizationEditor/LocalizationPanel/Libraries/LTextPlacesLibrary.h"
#include "MTranslationsTest.h"

TEST_CASE("Text places: each kind of place says what it is and has a button that fits")
{
    MTranslationsTest Test("");
    Test.Add("French", "[Language]\nCode = \"fr\"\nName = \"Français\"\n");
    const auto Describe = [&Test](const FTextPlace& Place)
    {
        const FTextPlaceView View = LTextPlacesLibrary::Describe(Place, *Test.Assets);
        return FString::Format("{} | {} | {}", View.Title, View.Detail, View.Button);
    };
    FTextPlace Code;
    Code.Owner = "Chest.cpp";
    Code.Line = 48;
    CHECK(Describe(Code) == "Chest.cpp | line 48 | Open Code");
    FTextPlace Default;
    Default.Owner = FString(FTextPlace::DefaultsOwner);
    Default.Property = "Item.Title";
    CHECK(Describe(Default) == "C++ | Item.Title | ");
    FTextPlace Asset;
    Asset.Asset = Test.Assets->GetEntries(FLocalizationAssetTypes::Language)[0].Id;
    Asset.Owner = "Crystal";
    Asset.Property = "Item.Title";
    CHECK(Describe(Asset) == "Crystal | Item.Title | Open Asset");
    FTextPlace Entity = Asset;
    Entity.Name = "Sign";
    Entity.Entity = FEntityId::New();
    CHECK(Describe(Entity) == "Crystal | Sign, Item.Title | Show Entity");
    FTextPlace Widget = Asset;
    Widget.Name = "Hint";
    Widget.Property.Clear();
    CHECK(Describe(Widget) == "Crystal | widget, Hint | Open Widget");
}
