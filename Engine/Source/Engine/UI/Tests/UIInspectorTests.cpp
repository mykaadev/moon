#include "Commands/MCommands.h"
#include "Developer/FUIDeveloper.h"
#include "Modules/MRegistries.h"
#include "UI/Data/FUIPanels.h"
#include "UI/MUIPanelRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("Only builds other than Shipping register the UI inspector's panel and commands")
{
    MRegistries Registries;
    Registries.Add<MUIPanelRegistry>();
    FUIDeveloper::Register(Registries);
    const bool bRegistered = !ENGINE_BUILD_SHIPPING;
    CHECK((Registries.Get<MUIPanelRegistry>().FindDesc(FUIPanels::Inspector) != nullptr) == bRegistered);
    for (const FStringView Id : {"ui.inspect", "ui.pick", "ui.code", "ui.style"})
    {
        CHECK((Registries.Get<MCommands>().Find(Id) != nullptr) == bRegistered);
    }
}

// The inspector's library, which Shipping builds leave out
#if !ENGINE_BUILD_SHIPPING

    #include "Developer/UIInspector/Library/FUIInspector.h"
    #include "UI/Data/FUIStyle.h"
    #include "UI/MUIWidgetRecorder.h"

    #include <imgui.h>

TEST_CASE("The UI inspector finds the smallest widget at a point, after the containers that hold it")
{
    const TArray<FUIWidgetRecord> Widgets = {
        {.Kind = "Window", .Id = "Details", .Min = {0.0f, 0.0f}, .Max = {400.0f, 300.0f}, .Parent = -1},
        {.Kind = "Properties", .Id = "Transform", .Min = {10.0f, 40.0f}, .Max = {390.0f, 120.0f}, .Parent = 0},
        {.Kind = "DragFloat", .Id = "Location.0", .Min = {200.0f, 50.0f}, .Max = {260.0f, 70.0f}, .Parent = 1},
        {.Kind = "Button", .Id = "Save", .Min = {10.0f, 200.0f}, .Max = {80.0f, 220.0f}, .Parent = 0},
    };
    CHECK(FUIInspector::FindPathAt(Widgets, {210.0f, 60.0f}) == TArray<int32>{0, 1, 2});
    CHECK(FUIInspector::FindPathAt(Widgets, {20.0f, 210.0f}) == TArray<int32>{0, 3});
    CHECK(FUIInspector::FindPathAt(Widgets, {20.0f, 150.0f}) == TArray<int32>{0});
    CHECK(FUIInspector::FindPathAt(Widgets, {500.0f, 500.0f}).IsEmpty());
    const TArray<int32> FieldPath = {0, 1, 2};
    CHECK(FUIInspector::DescribeWidget(Widgets, FieldPath) == "DragFloat 'Location.0' in Window 'Details' › Properties 'Transform'");
}

TEST_CASE("The UI inspector picks in the window in front, and shows the widget under the mouse while picking")
{
    // Details floats over the Viewport; the point lies in a gap of Details, over a button of the Viewport. A row of
    // Details scrolled above its window is not under a point
    const TArray<FUIWidgetRecord> Widgets = {
        {.Kind = "Window", .Id = "Viewport", .Min = {0.0f, 0.0f}, .Max = {800.0f, 600.0f}, .Parent = -1, .Layer = 1},
        {.Kind = "Button", .Id = "Play", .Min = {100.0f, 100.0f}, .Max = {140.0f, 120.0f}, .Parent = 0},
        {.Kind = "Window", .Id = "Details", .Min = {50.0f, 50.0f}, .Max = {300.0f, 300.0f}, .Parent = -1, .Layer = 4},
        {.Kind = "Button", .Id = "Save", .Min = {60.0f, 60.0f}, .Max = {90.0f, 80.0f}, .Parent = 2},
        {.Kind = "Row", .Id = "Scrolled", .Min = {60.0f, 20.0f}, .Max = {90.0f, 40.0f}, .Parent = 2},
    };
    CHECK(FUIInspector::FindPathAt(Widgets, {70.0f, 30.0f}) == TArray<int32>{0});
    CHECK(FUIInspector::FindPathAt(Widgets, {110.0f, 110.0f}) == TArray<int32>{2});
    CHECK(FUIInspector::FindPathAt(Widgets, {70.0f, 70.0f}) == TArray<int32>{2, 3});
    CHECK(FUIInspector::FindPathAt(Widgets, {400.0f, 110.0f}) == TArray<int32>{0});

    FUIInspectorData Data;
    const TArray<int32> Picked = {2, 3};
    CHECK(FUIInspector::GetShown(Data, Widgets, Picked, FVector2{400.0f, 110.0f}) == Picked);
    Data.bPicking = true;
    CHECK(FUIInspector::GetShown(Data, Widgets, Picked, FVector2{400.0f, 110.0f}) == TArray<int32>{0});
    CHECK(FUIInspector::GetShown(Data, Widgets, Picked, TOptional<FVector2>()) == Picked);
}

TEST_CASE("The UI inspector finds its pick again in a later frame and opens the tree down to it")
{
    const TArray<FUIWidgetRecord> Widgets = {
        {.Kind = "Window", .Id = "Outliner", .Min = {0.0f, 0.0f}, .Max = {200.0f, 300.0f}, .Parent = -1},
        {.Kind = "Button", .Id = "Add", .Min = {10.0f, 10.0f}, .Max = {60.0f, 30.0f}, .Parent = 0},
        {.Kind = "Window", .Id = "Details", .Min = {200.0f, 0.0f}, .Max = {400.0f, 300.0f}, .Parent = -1},
        {.Kind = "Properties", .Id = "Transform", .Min = {210.0f, 40.0f}, .Max = {390.0f, 120.0f}, .Parent = 2},
        {.Kind = "DragFloat", .Id = "Location.0", .Min = {300.0f, 50.0f}, .Max = {360.0f, 70.0f}, .Parent = 3},
    };
    FUIInspectorData Data;
    Data.bPicking = true;
    const TArray<int32> Path = FUIInspector::FindPathAt(Widgets, {310.0f, 60.0f});
    FUIInspector::Pick(Data, Widgets, Path);
    CHECK_FALSE(Data.bPicking);

    // The same widgets a frame later, after a new window
    TArray<FUIWidgetRecord> Later = Widgets;
    Later.Insert({.Kind = "Window", .Id = "Console", .Min = {0.0f, 300.0f}, .Max = {400.0f, 400.0f}, .Parent = -1}, 0);
    for (int32 Index = 1; Index < Later.Num(); ++Index)
    {
        Later[Index].Parent = Later[Index].Parent == -1 ? -1 : Later[Index].Parent + 1;
    }
    const TArray<int32> Picked = FUIInspector::FindPicked(Data, Later);
    CHECK(Picked == TArray<int32>{3, 4, 5});

    // Windows are rows; only the ones that hold the pick are open
    TArray<FUIInspectorRow> Rows = FUIInspector::GetRows(Data, Later, Picked);
    REQUIRE(Rows.Num() == 5);
    CHECK(Rows[1].Widget == 1);
    CHECK_FALSE(Rows[1].bOpen);
    CHECK(Rows[2].Widget == 3);
    CHECK(Rows[3].Depth == 1);
    CHECK(Rows[4].Widget == 5);
    CHECK(Rows[4].bSelected);

    // Folding Details hides what is inside it
    FUIInspector::ToggleFold(Data, Rows[2]);
    Rows = FUIInspector::GetRows(Data, Later, Picked);
    CHECK(Rows.Num() == 3);
}

TEST_CASE("The UI inspector names a file from its Engine or Projects folder")
{
    CHECK(FUIInspector::GetShortFile("/home/me/Projects/moon/Engine/Source/Engine/UI/Private/UI/Widgets/SUI.cpp") == "Engine/Source/Engine/UI/Private/UI/Widgets/SUI.cpp");
    CHECK(FUIInspector::GetShortFile("/home/me/Projects/moon/Projects/Sandbox/Source/Sandbox/SPanel.cpp") == "Projects/Sandbox/Source/Sandbox/SPanel.cpp");
    CHECK(FUIInspector::GetShortFile("Other.cpp") == "Other.cpp");
}

TEST_CASE("The UI inspector opens a line of code with the code editor's command line")
{
    const TArray<FString> Arguments = FUIInspector::GetCodeEditorArguments("code  --goto {File}:{Line}", "/src/SUI.cpp", 42);
    REQUIRE(Arguments.Num() == 3);
    CHECK(Arguments[0] == "code");
    CHECK(Arguments[1] == "--goto");
    CHECK(Arguments[2] == "/src/SUI.cpp:42");
    CHECK(FUIInspector::GetCodeEditorArguments("zed {File}:{Line}", "A.cpp", 7)[1] == "A.cpp:7");
    CHECK(FUIInspector::GetCodeEditorArguments("", "A.cpp", 7).IsEmpty());
    CHECK(FUIInspector::OpenCode("", "", 0).IsError());
}

TEST_CASE("A recorded widget built from another with the same box takes its place, inside a container that grows")
{
    ImGui::CreateContext();
    ImGuiIO& Io = ImGui::GetIO();
    Io.IniFilename = nullptr;
    Io.DisplaySize = {800.0f, 600.0f};
    Io.DeltaTime = 1.0f / 60.0f;
    Io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    MUIWidgetRecorder Recorder;
    Recorder.Start();
    Recorder.BeginFrame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize({400.0f, 300.0f});
    ImGui::Begin("Panel", nullptr, ImGuiWindowFlags_NoDecoration);
    const FVector2 Start{ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y};
    Recorder.BeginContainer("Properties", "Transform", "", {}, Start, Start);
    static_cast<void>(ImGui::Button("Save"));
    const FVector2 ButtonMin{ImGui::GetItemRectMin().x, ImGui::GetItemRectMin().y};
    const FVector2 ButtonMax{ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y};
    Recorder.AddLastWidget("Text", "Save", "Text", {});
    Recorder.AddLastWidget("Button", "Save", "Control, Text", {});
    Recorder.EndContainer();

    // A widget without an id takes the name its tooltip gives, and keeps it
    static_cast<void>(ImGui::Button("##Fold"));
    Recorder.AddLastWidget("IconButton", "", "Text", {});
    Recorder.NameLastWidget("Fold");
    Recorder.NameLastWidget("Other");
    ImGui::End();
    ImGui::EndFrame();
    Recorder.Start();
    Recorder.BeginFrame();
    ImGui::DestroyContext();

    const TArrayView<const FUIWidgetRecord> Widgets = Recorder.GetLastFrame();
    REQUIRE(Widgets.Num() == 3);
    CHECK(Widgets[0].Kind == "Properties");
    CHECK(Widgets[0].Min == ButtonMin);
    CHECK(Widgets[0].Max == ButtonMax);
    CHECK(Widgets[1].Kind == "Button");
    CHECK(Widgets[1].Tokens == "Control, Text");
    CHECK(Widgets[1].Parent == 0);
    CHECK(Widgets[2].Id == "Fold");
    CHECK(Widgets[2].Parent == -1);
}

TEST_CASE("The UI inspector reads and changes style tokens by name, and puts them back")
{
    FUIStyle Style;
    const FUIWidgetRecord Field{.Kind = "TextField", .Tokens = "Field, FramePadding , Rounding"};
    const TArray<FStringView> Tokens = FUIInspector::GetTokens(Field);
    REQUIRE(Tokens.Num() == 3);
    CHECK(Tokens[1] == "FramePadding");
    CHECK(FUIInspector::GetTokenText(Style, "Field") == FString("#0F1115"));
    CHECK(FUIInspector::GetTokenText(Style, "FramePadding") == FString("6, 3"));
    CHECK(FUIInspector::GetTokenText(Style, "Rounding") == FString("3"));
    CHECK(!FUIInspector::GetTokenText(Style, "Nothing").IsSet());
    CHECK(FUIInspector::GetPadding("CellPadding", Style.Metrics) == FVector2{6.0f, 1.0f});

    // Invalid text leaves the style as it was
    CHECK(!FUIInspector::SetToken(Style, "Rounding", "big"));
    CHECK(!FUIInspector::SetToken(Style, "Rounding", "500"));
    CHECK(!FUIInspector::SetToken(Style, "FramePadding", "6"));
    CHECK(!FUIInspector::SetToken(Style, "Field", "#12345"));
    CHECK(Style.Metrics.Rounding == 3.0f);

    FUIInspectorData Data;
    FUIInspector::EditToken(Data, Style, "Accent", "#FF66AA");
    FUIInspector::EditToken(Data, Style, "FramePadding", "8, 4");
    FUIInspector::EditToken(Data, Style, "Rounding", "wide");
    CHECK(FUIInspector::IsTokenChanged(Data, "Accent"));
    CHECK(FUIInspector::GetTokenEdit(Data, Style, "Rounding") == "wide");
    CHECK(FUIInspector::ApplyTokenEdits(Data, Style));
    CHECK(Style.Colors.Accent == FColor::FromHex(0xFF66AA));
    CHECK(Style.Metrics.FramePadding == FVector2{8.0f, 4.0f});
    CHECK(Style.Metrics.Rounding == 3.0f);
    CHECK(!FUIInspector::ApplyTokenEdits(Data, Style));

    FUIInspector::ResetToken(Data, Style, "FramePadding");
    CHECK(Style.Metrics.FramePadding == FVector2{6.0f, 3.0f});
    CHECK(!FUIInspector::IsTokenChanged(Data, "FramePadding"));
    FUIInspector::ResetTokens(Data, Style);
    CHECK(Style.Colors.Accent == FUIColors{}.Accent);
    CHECK(Data.TokenEdits.IsEmpty());
}

TEST_CASE("A widget a file lays out records behind every window, and opens at its line in the file")
{
    MUIWidgetRecorder Recorder;
    Recorder.Start();
    Recorder.BeginFrame();
    const int32 Screen = Recorder.AddWidget(
        {.Kind = "Screen", .Id = "Hud", .Min = {0.0f, 0.0f}, .Max = {800.0f, 600.0f}, .Site = {.File = "/m/Engine/Source/S.cpp", .Line = 9}, .AssetFile = "/m/Projects/Game/Content/UI/Hud.widget", .AssetLine = 2},
        true);
    const int32 Score = Recorder.AddWidget({.Kind = "Text", .Id = "Score##Hud", .Min = {20.0f, 20.0f}, .Max = {120.0f, 40.0f}, .Parent = Screen, .Site = {.File = "/m/Engine/Source/S.cpp", .Line = 50}, .AssetFile = "/m/Projects/Game/Content/UI/Hud.widget", .AssetLine = 6, .Facts = {{.Name = "Anchor", .Value = "TopLeft · 20, 20"}, {.Name = "Text", .Value = "SCORE {Score}"}}});
    Recorder.Start();
    Recorder.BeginFrame();
    const TArrayView<const FUIWidgetRecord> Widgets = Recorder.GetLastFrame();
    REQUIRE(Widgets.Num() == 2);
    CHECK(Widgets[Screen].Layer == -1);
    CHECK(Widgets[Score].Id == "Score");
    const TArray<int32> Path = FUIInspector::FindPathAt(Widgets, {30.0f, 30.0f});
    CHECK(Path == TArray<int32>{Screen, Score});
    const FString Report = FUIInspector::DescribePath(Widgets, Path);
    CHECK(Report.Contains("Anchor  TopLeft · 20, 20"));
    CHECK(Report.Contains("Text    SCORE {Score}"));
    CHECK(Report.Contains("Asset   Projects/Game/Content/UI/Hud.widget:6"));
    CHECK(Report.Contains("Code    Engine/Source/S.cpp:50"));

    FUIInspectorData Data;
    FUIInspector::SetShown(Data, &Widgets[Score]);
    CHECK(Data.ShownFile == "/m/Projects/Game/Content/UI/Hud.widget");
    CHECK(Data.ShownLine == 6);
    FUIWidgetRecord Coded = Widgets[Score];
    Coded.AssetFile = FString();
    FUIInspector::SetShown(Data, &Coded);
    CHECK(Data.ShownLine == 50);
    FUIInspector::SetShown(Data, nullptr);
    CHECK(Data.ShownLine == 0);
}

#endif
