#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "UI/Libraries/LUIColorGroupsLibrary.h"
#include "UI/Types/FUIStyle.h"

#include <doctest/doctest.h>

TEST_CASE("UI colors: a changed color is the only line saved, and it reads back")
{
    const FStructInfo& Struct = LReflectionLibrary::GetStruct<FUIColors>();
    FUIColors Colors;
    Colors.Accent = FColor::FromHex(0xA29BF5);
    const FString Text = LPropertyTextLibrary::WriteDocument(Struct, &Colors, "Colors");
    CHECK(Text.Contains("Accent"));
    CHECK_FALSE(Text.Contains("Chrome"));

    FUIColors Read;
    REQUIRE(LPropertyTextLibrary::ReadDocument(Struct, &Read, Text, "Colors").IsOk());
    CHECK(Read == Colors);
    CHECK_FALSE(Read == FUIColors());
}

TEST_CASE("UI colors: every token has a group, and the groups are in order")
{
    const TArray<FStringView>& Groups = LUIColorGroupsLibrary::GetGroups();
    for (const FPropertyInfo& Property : LReflectionLibrary::GetStruct<FUIColors>().Properties)
    {
        CHECK(Groups.Contains(LUIColorGroupsLibrary::GetGroup(Property.Name)));
    }
    CHECK(LUIColorGroupsLibrary::GetGroup("LineSoft") == "Lines");
    CHECK(LUIColorGroupsLibrary::GetGroup("TextMuted") == "Text");
    CHECK(LUIColorGroupsLibrary::GetGroup("TypeScene") == "Kinds");
    CHECK(LUIColorGroupsLibrary::IsTextColor("Text"));
    CHECK_FALSE(LUIColorGroupsLibrary::IsTextColor("TextDim"));
}

TEST_CASE("UI colors: no accent a user picks is a status color, and text reads on a panel")
{
    const FUIColors Defaults;
    for (const FUIAccent& Accent : LUIColorGroupsLibrary::GetAccents())
    {
        CHECK_FALSE(Accent.Color == Defaults.Ok);
        CHECK_FALSE(Accent.Color == Defaults.Warning);
        CHECK_FALSE(Accent.Color == Defaults.Error);
        CHECK(FColor::GetContrastRatio(Accent.Color, Defaults.Panel) >= LUIColorGroupsLibrary::MinTextContrast);
    }
    CHECK(LUIColorGroupsLibrary::GetAccents()[0].Color == Defaults.Accent);
    CHECK(FColor::GetContrastRatio(Defaults.Text, Defaults.Panel) >= LUIColorGroupsLibrary::MinTextContrast);
}
