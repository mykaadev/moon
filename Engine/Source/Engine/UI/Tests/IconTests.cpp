#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "MUITest.h"
#include "UI/Libraries/LUIIconFilesLibrary.h"
#include "UI/Objects/MUIIcons.h"

#include <doctest/doctest.h>
#include <imgui_internal.h>

TEST_CASE("Icons: every icon of the engine has a file that can be read")
{
    MUIIcons Icons(LUIIconFilesLibrary::GetAll());
    const uint32 Frame = Icons.FindCharacter("Garden.Nothing");
    for (int32 Index = 1; Index < static_cast<int32>(EUIIcon::Count); ++Index)
    {
        const EUIIcon Icon = static_cast<EUIIcon>(Index);
        INFO(LReflectionLibrary::GetEnum<EUIIcon>().Names[Index].GetCStr());
        const uint32 Character = Icons.FindCharacter(Icon);
        CHECK(Character != Frame);
        const FUIIconPicture& Picture = Icons.GetPicture(Icons.FindPlace(Character));
        CHECK(Picture.Width == 64);
        CHECK(Picture.Height == 64);
        CHECK(!Picture.bColored);
    }
    CHECK(Icons.FindPlace('A') == IndexNone);
}
