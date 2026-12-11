#include "Developer/UIInspector/Library/FUIInspector.h"
#include "UI/MUIWidgetRecorder.h"

#include <doctest/doctest.h>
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

TEST_CASE("The UI inspector names a file from its Engine or Projects folder")
{
    CHECK(FUIInspector::GetShortFile("/home/me/Projects/moon/Engine/Source/Engine/UI/Private/UI/Widgets/SUI.cpp") == "Engine/Source/Engine/UI/Private/UI/Widgets/SUI.cpp");
    CHECK(FUIInspector::GetShortFile("/home/me/Projects/moon/Projects/Sandbox/Source/Sandbox/SPanel.cpp") == "Projects/Sandbox/Source/Sandbox/SPanel.cpp");
    CHECK(FUIInspector::GetShortFile("Other.cpp") == "Other.cpp");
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
    ImGui::End();
    ImGui::EndFrame();
    Recorder.BeginFrame();
    ImGui::DestroyContext();

    const TArrayView<const FUIWidgetRecord> Widgets = Recorder.GetLastFrame();
    REQUIRE(Widgets.Num() == 2);
    CHECK(Widgets[0].Kind == "Properties");
    CHECK(Widgets[0].Min == ButtonMin);
    CHECK(Widgets[0].Max == ButtonMax);
    CHECK(Widgets[1].Kind == "Button");
    CHECK(Widgets[1].Tokens == "Control, Text");
    CHECK(Widgets[1].Parent == 0);
}
