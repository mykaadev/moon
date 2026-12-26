#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "MUITest.h"
#include "UI/Libraries/LUIIconFilesLibrary.h"
#include "UI/Objects/MUIIcons.h"

#include <doctest/doctest.h>
#include <imgui_internal.h>

/** A PNG file of a red pixel and a clear one */
static constexpr uint8 RedPicture[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02,
    0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0xF4, 0x22, 0x7F, 0x8A, 0x00, 0x00, 0x00, 0x0F, 0x49, 0x44, 0x41,
    0x54, 0x78, 0xDA, 0x63, 0xF8, 0xCF, 0xC0, 0x00, 0x44, 0x0C, 0x0C, 0x00, 0x0C, 0xFC, 0x01, 0xFF, 0xE5, 0x86, 0xA8, 0xD2,
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};

/** The file of the engine's own icon Name */
static const FUIIconFile* FindFile(FStringView Name)
{
    for (const FUIIconFile& File : LUIIconFilesLibrary::GetAll())
    {
        if (File.Name == Name)
        {
            return &File;
        }
    }
    return nullptr;
}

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

TEST_CASE("Icons: a changed file shows its new picture, and a broken one shows the frame")
{
    const FUIIconFile* const Play = FindFile("UI.Play");
    REQUIRE(Play != nullptr);
    const TResult<TArray<uint8>> White = LFileSystemLibrary::ReadBinaryFile(Play->Path);
    REQUIRE(White.IsOk());
    const FString Path = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("Rose-{}.png", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(Path, White.GetValue()).IsOk());

    FUIIconFile File;
    File.Name = "Garden.Rose";
    File.Path = Path;
    MUIIcons Icons(TArrayView<const FUIIconFile>(&File, 1));
    const int32 Place = Icons.FindPlace(Icons.FindCharacter("Garden.Rose"));
    REQUIRE(Place == 1);
    CHECK(Icons.GetPicture(Place).Width == 64);
    CHECK(!Icons.ForgetChanged());

    REQUIRE(LFileSystemLibrary::WriteBinaryFile(Path, RedPicture).IsOk());
    CHECK(Icons.ForgetChanged());
    CHECK(Icons.GetPicture(Place).Width == 2);
    CHECK(Icons.GetPicture(Place).bColored);
    CHECK(Icons.GetPicture(Place).Pixels == TArray<uint8>({255, 0, 0, 255, 0, 0, 0, 0}));
    CHECK(!Icons.ForgetChanged());

    REQUIRE(LFileSystemLibrary::WriteTextFile(Path, "This is no picture, and it is longer").IsOk());
    CHECK(Icons.ForgetChanged());
    CHECK(Icons.GetPicture(Place).Pixels == Icons.GetPicture(0).Pixels);
    CHECK(LFileSystemLibrary::DeleteFile(Path).IsOk());
}

TEST_CASE("Icons: a name without a file gives the frame")
{
    MUIIcons Icons(TArrayView<const FUIIconFile>{});
    CHECK(Icons.FindPlace(Icons.FindCharacter("Garden.Rose")) == 0);
    CHECK(Icons.FindPlace(Icons.FindCharacter(EUIIcon::Play)) == 0);
    CHECK(Icons.GetPicture(0).Width > 0);
}

TEST_CASE("Icons: an icon is as high as its text wants it, at every size")
{
    TArray<float> Heights;
    MUITest Test([&Heights]()
    {
        Heights.Clear();
        const FString Text = LUILibrary::IconText(EUIIcon::Square);
        unsigned int Character = 0;
        ImTextCharFromUtf8(&Character, Text.GetCStr(), nullptr);
        for (const float Size : {16.0f, 100.0f})
        {
            const ImFontGlyph* const Glyph = ImGui::GetFont()->GetFontBaked(Size)->FindGlyph(static_cast<ImWchar>(Character));
            Heights.Add(Glyph->Y1 - Glyph->Y0);
            Heights.Add(Glyph->X1 - Glyph->X0);
        }
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(1);
    REQUIRE(Heights.Num() == 4);
    CHECK(Heights[0] == doctest::Approx(15.0f));
    CHECK(Heights[1] == doctest::Approx(15.0f));
    CHECK(Heights[2] == doctest::Approx(96.0f));
    CHECK(Heights[3] == doctest::Approx(96.0f));
}
