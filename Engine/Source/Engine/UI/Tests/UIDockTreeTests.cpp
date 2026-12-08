#include "UI/Library/FUIDockTrees.h"
#include "UI/MUIPanelRegistry.h"

#include <doctest/doctest.h>
#include <imgui_internal.h>

// Runs one docking UI frame with no window to show it, for the dock tree tests
class FUIDockTreeTestLibrary final
{
public: // Functions
    FUIDockTreeTestLibrary() = delete;

    /** Starts a UI frame of 1280 by 720 points with docking on */
    static void BeginFrame()
    {
        ImGui::CreateContext();
        ImGuiIO& Io = ImGui::GetIO();
        Io.DisplaySize = {1280.0f, 720.0f};
        Io.DeltaTime = 1.0f / 60.0f;
        Io.IniFilename = nullptr;
        Io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        Io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        ImGui::NewFrame();
    }

    /** Ends the frame begun by BeginFrame and frees the UI */
    static void EndFrame()
    {
        ImGui::EndFrame();
        ImGui::DestroyContext();
    }

    /** A layout of an outliner column on the left and the central area on the right; the column also names a panel that does not exist */
    static FUILayout MakeLayout()
    {
        FUILayout Layout;
        Layout.Nodes.Add({.Id = 1, .bSplit = true, .Axis = 'X', .Ratio = 0.25f, .Children = {2, 3}});
        Layout.Nodes.Add({.Id = 2, .Tabs = {"Test.Outliner", "Test.Missing"}, .Docks = {EUIDock::Left}});
        Layout.Nodes.Add({.Id = 3, .bCentral = true, .Docks = {EUIDock::Center}});
        return Layout;
    }
};

// The dock space's id in these tests
static constexpr uint32 TestDockSpace = 0x5EED;

TEST_CASE("A layout builds into dock nodes and reads back with the same shape")
{
    FUIDockTreeTestLibrary::BeginFrame();
    MUIPanelRegistry Panels;
    Panels.Register({.Id = "Test.Outliner", .Title = "Outliner", .DefaultDock = EUIDock::Left});
    FUIDockTree Tree;
    TArray<FString> Docked;
    TArray<FString> ActiveTabs;
    FUIDockTrees::Build(FUIDockTreeTestLibrary::MakeLayout(), TestDockSpace, Panels, 1.0f, Tree, Docked, ActiveTabs);

    // The registered panel docks; the missing one is kept with its node, for saving
    CHECK(Docked == TArray<FString>{"Test.Outliner"});
    const uint32 Left = Tree.Nodes[static_cast<int32>(EUIDock::Left)];
    REQUIRE(Left != 0);
    CHECK(Tree.Nodes[static_cast<int32>(EUIDock::Center)] != 0);
    REQUIRE(Tree.UnknownTabs.Find(Left) != nullptr);
    CHECK(Tree.UnknownTabs.Find(Left)->Contains(FString("Test.Missing")));

    FUILayout Captured;
    REQUIRE(FUIDockTrees::Capture(Tree, TestDockSpace, 1.0f, Captured));
    REQUIRE(Captured.Nodes.Num() == 3);
    CHECK(Captured.Nodes[0].bSplit);
    CHECK(Captured.Nodes[0].Axis == 'X');
    CHECK(Captured.Nodes[0].Ratio == doctest::Approx(0.25f).epsilon(0.02f));
    CHECK(Captured.Nodes[1].Tabs.Contains(FString("Test.Missing")));
    CHECK(Captured.Nodes[1].Docks.Contains(EUIDock::Left));
    CHECK(Captured.Nodes[2].bCentral);
    CHECK(Captured.Nodes[2].Docks.Contains(EUIDock::Center));
    FUIDockTreeTestLibrary::EndFrame();
}

TEST_CASE("A side of a layout with nothing to show gives its space to the central area and keeps its tabs")
{
    FUIDockTreeTestLibrary::BeginFrame();
    MUIPanelRegistry Panels;
    FUIDockTree Tree;
    TArray<FString> Docked;
    TArray<FString> ActiveTabs;
    FUIDockTrees::Build(FUIDockTreeTestLibrary::MakeLayout(), TestDockSpace, Panels, 1.0f, Tree, Docked, ActiveTabs);
    CHECK(Docked.IsEmpty());

    FUILayout Captured;
    REQUIRE(FUIDockTrees::Capture(Tree, TestDockSpace, 1.0f, Captured));
    REQUIRE(Captured.Nodes.Num() == 1);
    CHECK(Captured.Nodes[0].bCentral);
    CHECK(Captured.Nodes[0].Tabs.Contains(FString("Test.Outliner")));
    CHECK(Captured.Nodes[0].Tabs.Contains(FString("Test.Missing")));
    FUIDockTreeTestLibrary::EndFrame();
}

TEST_CASE("A dock position the layout lacks is split off the central area once, and right-side docks share it")
{
    FUIDockTreeTestLibrary::BeginFrame();
    MUIPanelRegistry Panels;
    Panels.Register({.Id = "Test.Outliner", .Title = "Outliner", .DefaultDock = EUIDock::Left});
    FUIDockTree Tree;
    TArray<FString> Docked;
    TArray<FString> ActiveTabs;
    FUIDockTrees::Build(FUIDockTreeTestLibrary::MakeLayout(), TestDockSpace, Panels, 1.0f, Tree, Docked, ActiveTabs);

    const uint32 Left = Tree.Nodes[static_cast<int32>(EUIDock::Left)];
    const uint32 Center = Tree.Nodes[static_cast<int32>(EUIDock::Center)];
    CHECK(FUIDockTrees::EnsureNode(Tree, TestDockSpace, EUIDock::Left, 1.0f) == Left);
    const uint32 Right = FUIDockTrees::EnsureNode(Tree, TestDockSpace, EUIDock::Right, 1.0f);
    CHECK(Right != 0);
    CHECK(Right != Left);
    CHECK(Right != Center);
    CHECK(FUIDockTrees::EnsureNode(Tree, TestDockSpace, EUIDock::Right, 1.0f) == Right);
    CHECK(FUIDockTrees::EnsureNode(Tree, TestDockSpace, EUIDock::RightTop, 1.0f) == Right);

    // A panel's window name keeps its id after the title, which reads back
    const FUIPanelDesc Desc{.Id = "Test.Log", .Title = "Log"};
    CHECK(FUIDockTrees::GetPanelId(FUIDockTrees::GetWindowName(Desc)) == FStringView("Test.Log"));
    FUIDockTreeTestLibrary::EndFrame();
}
