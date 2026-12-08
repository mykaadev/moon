#include "UI/Library/FUIDockTrees.h"
#include "UI/MUIPanelRegistry.h"

#include <doctest/doctest.h>
#include <imgui_internal.h>

// One docking UI frame of 1280 by 720 points with no window to show it, begun when made and ended when it goes, so a
// failed check never leaves the frame open for the next test
struct FUIDockTreeTestFrame final
{
    /** Starts the frame */
    FUIDockTreeTestFrame()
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

    /** Ends the frame and frees the UI */
    ~FUIDockTreeTestFrame()
    {
        ImGui::EndFrame();
        ImGui::DestroyContext();
    }

    FUIDockTreeTestFrame(const FUIDockTreeTestFrame&) = delete;
    FUIDockTreeTestFrame& operator=(const FUIDockTreeTestFrame&) = delete;
};

// The layouts of the dock tree tests
class FUIDockTreeTestLibrary final
{
public: // Functions
    FUIDockTreeTestLibrary() = delete;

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
    const FUIDockTreeTestFrame Frame;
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
}

TEST_CASE("A side of a layout with nothing to show gives its space to the central area and keeps its tabs")
{
    const FUIDockTreeTestFrame Frame;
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
}

TEST_CASE("A dock position the layout lacks is split off the central area once, and right-side docks share it")
{
    const FUIDockTreeTestFrame Frame;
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
}

TEST_CASE("A captured layout keeps a closed panel's window at its tab, and an open undocked one floating")
{
    const FUIDockTreeTestFrame Frame;
    MUIPanelRegistry Panels;
    const FUIPanelDesc Outliner{.Id = "Test.Outliner", .Title = "Outliner", .DefaultDock = EUIDock::Left};
    const FUIPanelDesc Log{.Id = "Test.Log", .Title = "Log"};
    Panels.Register(Outliner);
    FUIDockTree Tree;
    TArray<FString> Docked;
    TArray<FString> ActiveTabs;
    FUIDockTrees::Build(FUIDockTreeTestLibrary::MakeLayout(), TestDockSpace, Panels, 1.0f, Tree, Docked, ActiveTabs);

    // The outliner's window is docked by the build; the log's is placed by hand and left undocked
    ImGui::Begin(FUIDockTrees::GetWindowName(Outliner).GetCStr());
    ImGui::End();
    ImGui::SetNextWindowPos({100.0f, 50.0f});
    ImGui::SetNextWindowSize({300.0f, 200.0f});
    ImGui::Begin(FUIDockTrees::GetWindowName(Log).GetCStr());
    ImGui::End();

    FUILayout Captured;
    Captured.Panels.Open = {"Test.Log"};
    REQUIRE(FUIDockTrees::Capture(Tree, TestDockSpace, 1.0f, Captured));
    REQUIRE(Captured.Nodes.Num() == 3);
    CHECK(Captured.Nodes[1].Tabs.Contains(FString("Test.Outliner")));
    REQUIRE(Captured.Floating.Num() == 1);
    CHECK(Captured.Floating[0].Panel == "Test.Log");
    CHECK(Captured.Floating[0].Position.X == doctest::Approx(100.0f));
    CHECK(Captured.Floating[0].Size.Y == doctest::Approx(200.0f));
}
