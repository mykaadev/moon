#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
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
