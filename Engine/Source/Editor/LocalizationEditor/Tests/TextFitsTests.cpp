#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "GameUI/Types/GameWidgets.h"
#include "LocalizationEditor/TextFits/Objects/MTextFits.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

#include <doctest/doctest.h>
#include <imgui.h>

TEST_CASE("Text fits: a translation is measured in the widget that shows it, and its letters are looked for in the font")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonTextFitsTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    REQUIRE(LAssetFileLibrary::Create(LAssetFileLibrary::GetPath(Directory, "Menu"), "Widget",
        "[Widget]\n\n[[Node]]\nName = \"Quit\"\nWhat = { Type = \"ButtonContent\", Text = \"Quit\" }\nSize = [120.0, 40.0]\n").IsOk());
    MKindRegistry Kinds;
    Kinds.Register<FWidgetContent, FButtonContent>("ButtonContent");
    MAssetTypeRegistry AssetTypes;
    FGameUIAssetTypes::Register(AssetTypes);
    const TUniquePtr<MAssetRegistry> Assets = MAssetRegistry::Create(Directory, AssetTypes).StealValue();
    FWindowDesc Desc;
    Desc.Title = "Text fits test";
    Desc.bOffscreen = true;
    const TResult<TUniquePtr<MWindow>> Window = MWindow::Create(Desc);
    if (Window.IsError())
    {
        MESSAGE("Offscreen window unavailable: ", Window.GetError().Message.GetCStr());
        return;
    }
    MSettingRegistry Settings;
    MUIPanelRegistry Panels;
    const TUniquePtr<MUIContext> UI = MUIContext::Create(Settings, Panels, **Window).StealValue();

    // A renderer says this once it draws; here the letters are only measured
    ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    MTextFits Fits = MTextFits(*Assets, *UI);
    FProjectText Text;
    Text.Source = "Quit";
    FTextPlace& Place = Text.Places.Emplace();
    Place.Asset = Assets->GetEntries(FGameUIAssetTypes::Widget)[0].Id;
    Place.Name = "Quit";
    const auto Check = [&Fits, &Text, &UI](const FString& Words)
    {
        UI->BeginFrame(1.0f / 60.0f);
        const TArray<FTextFit> Found = Fits.Check(Text, Words);
        (void)UI->EndFrame();
        return Found;
    };
    const TArray<FTextFit> Short = Check("Quitter");
    REQUIRE(Short.Num() == 2);
    CHECK(Short[0].Title == "Width in Menu");
    CHECK(Short[0].Detail.EndsWith(" of 120"));
    CHECK(Short[0].bGood);
    CHECK(Short[1].Detail == "all there");
    CHECK(Short[1].bGood);
    const TArray<FTextFit> Long = Check("Quitter le jeu et revenir au bureau");
    REQUIRE(Long.Num() == 2);
    CHECK(Long[0].Detail.EndsWith(" of 120"));
    CHECK_FALSE(Long[0].bGood);
    CHECK(Long[1].bGood);
    const TArray<FTextFit> Foreign = Check("終了");
    REQUIRE(Foreign.Num() == 2);
    CHECK(Foreign[0].bGood);
    CHECK(Foreign[1].Detail == "no 終了");
    CHECK_FALSE(Foreign[1].bGood);
    CHECK(Check("").IsEmpty());

    // No widget of that name shows the text any more
    Place.Name = "Gone";
    CHECK(Check("Quitter").IsEmpty());
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
}
