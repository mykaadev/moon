#include "CoreMinimal.h"
#include "Reflection/Library/FPropertyText.h"
#include "UI/Data/FUIStyle.h"
#include "UI/Library/FUIColorGroups.h"

#include <doctest/doctest.h>

TEST_CASE("UI colors: a changed color is the only line saved, and it reads back")
{
    const FStructInfo& Struct = FReflection::GetStruct<FUIColors>();
    FUIColors Colors;
    Colors.Accent = FColor::FromHex(0xA29BF5);
    const FString Text = FPropertyText::WriteDocument(Struct, &Colors, "Colors");
    CHECK(Text.Contains("Accent"));
    CHECK_FALSE(Text.Contains("Chrome"));

    FUIColors Read;
    REQUIRE(FPropertyText::ReadDocument(Struct, &Read, Text, "Colors").IsOk());
    CHECK(Read == Colors);
    CHECK_FALSE(Read == FUIColors());
}

TEST_CASE("UI colors: every token has a group, and the groups are in order")
{
    const TArray<FStringView>& Groups = FUIColorGroups::GetGroups();
    for (const FPropertyInfo& Property : FReflection::GetStruct<FUIColors>().Properties)
    {
        CHECK(Groups.Contains(FUIColorGroups::GetGroup(Property.Name)));
    }
    CHECK(FUIColorGroups::GetGroup("LineSoft") == "Lines");
    CHECK(FUIColorGroups::GetGroup("TextMuted") == "Text");
    CHECK(FUIColorGroups::GetGroup("TypeScene") == "Kinds");
    CHECK(FUIColorGroups::IsTextColor("Text"));
    CHECK_FALSE(FUIColorGroups::IsTextColor("TextDim"));
}

TEST_CASE("UI colors: no accent a user picks is a status color, and text reads on a panel")
{
    const FUIColors Defaults;
    for (const FUIAccent& Accent : FUIColorGroups::GetAccents())
    {
        CHECK_FALSE(Accent.Color == Defaults.Ok);
        CHECK_FALSE(Accent.Color == Defaults.Warning);
        CHECK_FALSE(Accent.Color == Defaults.Error);
        CHECK(FColor::GetContrastRatio(Accent.Color, Defaults.Panel) >= FUIColorGroups::MinTextContrast);
    }
    CHECK(FUIColorGroups::GetAccents()[0].Color == Defaults.Accent);
    CHECK(FColor::GetContrastRatio(Defaults.Text, Defaults.Panel) >= FUIColorGroups::MinTextContrast);
}
