#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "LocalizationEditor/TextFits/Libraries/LTextFitsLibrary.h"
#include "LocalizationEditor/TextFits/Objects/MTextFits.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

#include <doctest/doctest.h>
#include <imgui.h>

TEST_CASE("Text fits: a text is measured with each option of its choices and without the values")
{
    CHECK(LTextFitsLibrary::GetSamples("Quitter") == TArray<FString>({"Quitter"}));
    CHECK(LTextFitsLibrary::GetSamples("{Count} pièces") == TArray<FString>({" pièces"}));
    CHECK(LTextFitsLibrary::GetSamples("Une {Count|one:pièce|other:pile de pièces}") == TArray<FString>({"Une pile de pièces", "Une pièce"}));
    CHECK(LTextFitsLibrary::GetSamples("").Num() == 1);
}

TEST_CASE("Text fits: a widget has a width when it does not follow its words or the screen")
{
    FWidgetTree Tree;
    const auto Add = [&Tree](int32 Parent, EWidgetAnchor Anchor, float Width, float Offset)
    {
        FWidgetNode& Node = Tree.Nodes.Emplace();
        Node.ParentIndex = Parent;
        Node.Anchor = Anchor;
        Node.Size = FVector2(Width, 40.0f);
        Node.Offset = FVector2(Offset, 0.0f);
    };
    Add(-1, EWidgetAnchor::Center, 300.0f, 0.0f);
    Add(0, EWidgetAnchor::Fill, 0.0f, 20.0f);
    Add(-1, EWidgetAnchor::Fill, 0.0f, 20.0f);
    Add(0, EWidgetAnchor::TopLeft, 0.0f, 20.0f);
    CHECK(LTextFitsLibrary::GetWidth(Tree, 0) == 300.0f);
    CHECK(LTextFitsLibrary::GetWidth(Tree, 1) == 260.0f);
    CHECK_FALSE(LTextFitsLibrary::GetWidth(Tree, 2).IsSet());
    CHECK_FALSE(LTextFitsLibrary::GetWidth(Tree, 3).IsSet());
}

TEST_CASE("Text fits: a translation is measured in the widget that shows it, and its letters are looked for in the font")
{
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonTextFitsTest-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Directory).IsOk());
    REQUIRE(LAssetFileLibrary::Create(LAssetFileLibrary::GetPath(Directory, "Menu"), "Widget",
        "[Widget]\n\n[[Node]]\nName = \"Quit\"\nType = \"Button\"\nText = \"Quit\"\nSize = [120.0, 40.0]\n").IsOk());
    MAssetTypeRegistry AssetTypes;
    const MWidgetTypeRegistry WidgetTypes;
    FGameUIAssetTypes::Register(AssetTypes, WidgetTypes);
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
    MTextFits Fits = MTextFits(*Assets, WidgetTypes, *UI);
    FProjectText Text;
    Text.Source = "Quit";
    FTextPlace& Place = Text.Places.Emplace();
    Place.Asset = Assets->GetEntries(FGameUIAssetTypes::Widget)[0].Id;
    Place.Name = "Quit";
    const auto Check = [&Fits, &Text, &UI](const FString& Words)
    {
        UI->BeginFrame();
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
