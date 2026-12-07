#include "UI/MUIContext.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "UI/Data/FUIPanelState.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

#include <cfloat>
#include <cstdlib>
#include <initializer_list>

static constexpr FLogCategory LogUI{"UI"};

// The id of the dock space that holds the panels
static constexpr const char* DockSpaceName = "MoonDockSpace";

// The engine's preset layouts, compiled into the program
static constexpr unsigned char DefaultLayoutData[] = {
#embed "../../../../../Config/Layouts/Default.toml"
};

static constexpr unsigned char LevelDesignLayoutData[] = {
#embed "../../../../../Config/Layouts/LevelDesign.toml"
};

static constexpr unsigned char DebugLayoutData[] = {
#embed "../../../../../Config/Layouts/Debug.toml"
};

static constexpr unsigned char MinimalLayoutData[] = {
#embed "../../../../../Config/Layouts/Minimal.toml"
};

static constexpr unsigned char InsightsLayoutData[] = {
#embed "../../../../../Config/Layouts/Insights.toml"
};

// The preset layouts by name
class FUIPresetLayouts final
{
public: // Functions
    FUIPresetLayouts() = delete;

    /** The names of the presets, in menu order */
    [[nodiscard]] static TArrayView<const FStringView> GetNames()
    {
        static constexpr FStringView Names[] = {"Default", "Level design", "Debug", "Minimal", "Insights"};
        return Names;
    }

    /** The text of the preset Name, or empty */
    [[nodiscard]] static FStringView GetText(FStringView Name)
    {
        if (Name == "Default")
        {
            return ToText(DefaultLayoutData, sizeof(DefaultLayoutData));
        }
        if (Name == "Level design")
        {
            return ToText(LevelDesignLayoutData, sizeof(LevelDesignLayoutData));
        }
        if (Name == "Debug")
        {
            return ToText(DebugLayoutData, sizeof(DebugLayoutData));
        }
        if (Name == "Minimal")
        {
            return ToText(MinimalLayoutData, sizeof(MinimalLayoutData));
        }
        if (Name == "Insights")
        {
            return ToText(InsightsLayoutData, sizeof(InsightsLayoutData));
        }
        return {};
    }

private:
    /** Embedded bytes as text */
    [[nodiscard]] static FStringView ToText(const unsigned char* Data, std::size_t Size)
    {
        return FStringView(reinterpret_cast<const char*>(Data), static_cast<int32>(Size));
    }
};

void MUIContext::SetPanelsVisible(bool bVisible)
{
    bPanelsVisible = bVisible;
}

const FUIPanel* MUIContext::FindPanel(FStringView Id) const
{
    return Panels.GetPanels().FindByPredicate([Id](const FUIPanel& Panel)
        { return Panel.Desc.HasId(Id); });
}

void MUIContext::FocusPanel(FStringView Id)
{
    // A panel that registers later opens in front
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr)
    {
        PanelsToFocus.Add(FString(Id));
        return;
    }

    // A closed panel opens where it was; when that place is gone, at its default dock
    if (!Panel->bOpen && bDockTreeBuilt)
    {
        const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
        if (Window != nullptr && Window->DockId != 0 && ImGui::DockBuilderGetNode(Window->DockId) == nullptr)
        {
            MovePanel(Id, Panel->Desc.DefaultDock);
        }
    }
    Panels.SetOpen(Id, true);
    PanelsToFocus.Add(FString(Id));
}

bool MUIContext::IsPanelInFront(FStringView Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || !Panel->bOpen)
    {
        return false;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
    if (Window == nullptr)
    {
        return false;
    }
    return Window->DockNode == nullptr ? !Window->Collapsed : Window->DockNode->VisibleWindow == Window;
}

void MUIContext::MovePanel(FStringView Id, EUIDock Dock)
{
    PendingMoves.Add(FString(Id), Dock);
}

void MUIContext::ApplyCommandLine(const MCommandLine& CommandLine)
{
    if (const TOptional<FString> Layout = CommandLine.GetValue("Layout"))
    {
        ApplyLayout(Layout.GetValue());
        SetPanelsVisible(true);
    }
    if (const TOptional<FString> Shown = CommandLine.GetValue("ShowPanels"))
    {
        FUIPanelState State;
        State.Open = Shown.GetValue().Split(",", true);
        Panels.LoadState(State);
        for (const FString& Id : State.Open)
        {
            FocusPanel(Id);
        }
        SetPanelsVisible(true);
    }
}

void MUIContext::ApplyLayout(FStringView Name)
{
    TResult<FUILayout> Layout = FindLayout(Name);
    if (Layout.IsError())
    {
        Notify(EUINotify::Error, Layout.GetError().Message);
        return;
    }
    Layout->Name = FString(Name);
    Layout->bModified = false;
    PendingLayout = Layout.StealValue();
    LayoutName = FString(Name);
    bLayoutModified = false;
}

void MUIContext::ResetLayout()
{
    ApplyLayout(DefaultLayoutName);
}

TResult<void> MUIContext::SaveLayoutAs(FStringView Name)
{
    const FString Trimmed = FString(Name).TrimStartAndEnd();
    if (Trimmed.IsEmpty())
    {
        return MakeError("Enter a name.");
    }
    for (const char Character : Trimmed)
    {
        const bool bAllowed = (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || (Character >= '0' && Character <= '9') || Character == ' ' || Character == '-' || Character == '_';
        if (!bAllowed)
        {
            return MakeError("A layout name can have letters, digits, spaces, '-' and '_'; '{}' is not allowed.", FStringView(&Character, 1));
        }
    }
    if (IsPresetLayout(Trimmed))
    {
        return MakeError("\xE2\x80\x9C{}\xE2\x80\x9D is a preset name. Pick another.", Trimmed);
    }
    const FString Directory = GetSavedLayoutDirectory();
    if (Directory.IsEmpty())
    {
        return MakeError("This application does not keep layouts.");
    }

    FUILayout Layout = CaptureLayout();
    Layout.Name = Trimmed;
    Layout.bModified = false;
    if (const TResult<void> Created = FFileSystem::CreateDirectories(Directory); Created.IsError())
    {
        return Created.GetError();
    }
    if (const TResult<void> Saved = FFileSystem::WriteTextFile(FPath::Combine(Directory, FString::Format("{}.toml", Trimmed)), FUILayouts::ToToml(Layout)); Saved.IsError())
    {
        return Saved.GetError();
    }
    LayoutName = Trimmed;
    bLayoutModified = false;
    LayoutBaseline = GetLayoutShape();
    bSettingsDirty = true;
    return {};
}

TArray<FString> MUIContext::GetLayoutNames() const
{
    TArray<FString> Names;
    for (const FStringView Name : FUIPresetLayouts::GetNames())
    {
        Names.Add(FString(Name));
    }

    TArray<FString> Saved;
    const FString Directory = GetSavedLayoutDirectory();
    if (!Directory.IsEmpty() && FFileSystem::IsDirectory(Directory))
    {
        if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory); Files.IsOk())
        {
            for (const FString& File : Files.GetValue())
            {
                if (FPath::GetExtension(File).Equals("toml", ECaseSensitivity::Insensitive))
                {
                    Saved.AddUnique(FPath::GetBaseFileName(File));
                }
            }
        }
    }
    Saved.Sort();
    Names.Append(Saved);
    return Names;
}

bool MUIContext::IsPresetLayout(FStringView Name)
{
    for (const FStringView Preset : FUIPresetLayouts::GetNames())
    {
        if (Preset.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return true;
        }
    }
    return false;
}

void MUIContext::OpenSaveLayoutDialog()
{
    bSaveLayoutDialogRequested = true;
    if (!IsPresetLayout(LayoutName))
    {
        SaveLayoutName = LayoutName;
        return;
    }
    const TArray<FString> Names = GetLayoutNames();
    int32 Number = 1;
    while (Names.Contains(FString::Format("My layout {}", Number)))
    {
        ++Number;
    }
    SaveLayoutName = FString::Format("My layout {}", Number);
}

TResult<void> MUIContext::SetSettingsFile(FStringView Path)
{
    SettingsPath = FString(Path);
    if (!FFileSystem::IsFile(Path))
    {
        SavedPanelRevision = Panels.GetRevision();
        return {};
    }

    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    TResult<FUILayout> Layout = FUILayouts::Parse(Text.GetValue(), Path);
    if (Layout.IsError())
    {
        return MakeError("{} Delete the file to start with the default layout.", Layout.GetError().Message);
    }
    Panels.LoadState(Layout->Panels);
    LayoutName = Layout->Name;
    bLayoutModified = Layout->bModified;
    if (!Layout->Nodes.IsEmpty() || !Layout->Floating.IsEmpty())
    {
        PendingLayout = Layout.GetValue();
    }
    KnownLayout = Layout.StealValue();
    SavedPanelRevision = Panels.GetRevision();
    return {};
}

void MUIContext::DrawPanels()
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const ImGuiID DockSpaceId = ImHashStr(DockSpaceName);

    // Changes to the dock tree go before the dock space is drawn in this frame
    if (!bDockTreeBuilt && !PendingLayout.IsSet())
    {
        TResult<FUILayout> Default = FindLayout(DefaultLayoutName);
        PendingLayout = Default.IsOk() ? Default.StealValue() : FUILayout();

        // The panels the user opened and closed last time win over the layout's lists; without that, the layout's lists decide
        if (Panels.HasSavedState() || !Default.IsOk())
        {
            PendingLayout->Panels = Panels.SaveState();
        }
        LayoutName = Default.IsOk() ? DefaultLayoutName : FString("Default");
    }
    if (PendingLayout.IsSet())
    {
        BuildLayout(PendingLayout.GetValue(), DockSpaceId);
        PendingLayout.Reset();
        bDockTreeBuilt = true;
        FramesSinceLayoutBuilt = 0;
        LayoutBaseline.Clear();
        bSettingsDirty = true;
    }
    PlacePanels(DockSpaceId);

    ImGui::DockSpaceOverViewport(DockSpaceId, Viewport, ImGuiDockNodeFlags_PassthruCentralNode);

    const TArray<FUIPanel>& List = Panels.GetPanels();
    for (int32 Index = 0; Index < List.Num(); ++Index)
    {
        if (!List[Index].bOpen)
        {
            continue;
        }
        const FUIPanelDesc& Desc = List[Index].Desc;
        const FString Name = GetWindowName(Desc);
        ImGui::SetNextWindowSize(ImVec2(320.0f * GetScale(), 240.0f * GetScale()), ImGuiCond_FirstUseEver);

        // Setting the position takes a docked window out of its dock. A floating panel stays inside the window
        if (const FUILayoutFloating* const Floating = PendingFloating.Find(Desc.Id))
        {
            const ImVec2 Size(FMath::Min(Floating->Size.X * GetScale(), Viewport->WorkSize.x), FMath::Min(Floating->Size.Y * GetScale(), Viewport->WorkSize.y));
            const ImVec2 Position(
                FMath::Clamp(Viewport->Pos.x + Floating->Position.X * GetScale(), Viewport->WorkPos.x, Viewport->WorkPos.x + Viewport->WorkSize.x - Size.x),
                FMath::Clamp(Viewport->Pos.y + Floating->Position.Y * GetScale(), Viewport->WorkPos.y, Viewport->WorkPos.y + Viewport->WorkSize.y - Size.y));
            ImGui::SetNextWindowPos(Position, ImGuiCond_Always);
            ImGui::SetNextWindowSize(Size, ImGuiCond_Always);
            PendingFloating.Remove(Desc.Id);
        }
        const bool bFocus = PanelsToFocus.Contains(Desc.Id);
        if (bFocus)
        {
            ImGui::SetNextWindowFocus();
        }

        // Docking places windows through their settings, which live in memory only. A tab is only
        // its title: the tab menu and the Window menu close panels, so there are no close buttons,
        // no tab-list button and no collapse arrow
        ImGuiWindowClass Class;
        Class.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton;
        ImGui::SetNextWindowClass(&Class);
        const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoCollapse | (Desc.bPassesKeys ? ImGuiWindowFlags_NoNavInputs : ImGuiWindowFlags_None);
        if (Desc.bEdgeToEdge)
        {
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, ImGui::GetStyle().WindowPadding.y));
        }
        const bool bVisible = ImGui::Begin(Name.GetCStr(), nullptr, Flags);
        if (Desc.bEdgeToEdge)
        {
            ImGui::PopStyleVar();
        }

        // A new window takes focus before docking moves it, so ask again after its first frame
        if (bFocus && !ImGui::IsWindowAppearing())
        {
            PanelsToFocus.Remove(Desc.Id);
        }
        DrawTabMenu(List[Index]);
        if (bVisible)
        {
            ImGui::PushItemWidth(-FLT_MIN);
            if (Desc.Draw)
            {
                Desc.Draw();
            }
            ImGui::PopItemWidth();
        }
        ImGui::End();
    }
    UpdateLayoutModified();
}

void MUIContext::PlacePanels(uint32 DockSpaceId)
{
    // Panels that the layout does not place go where the layout keeps their id, or else to their default dock, once
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        if (PlacedPanels.Contains(Panel.Desc.Id))
        {
            continue;
        }
        PlacedPanels.Add(Panel.Desc.Id);

        uint32 KeptNode = 0;
        for (auto& [Node, Tabs] : UnknownTabs)
        {
            const int32 Index = Tabs.IndexOfByPredicate([&Panel](const FString& Tab)
                { return Panel.Desc.HasId(Tab); });
            if (Index != IndexNone && ImGui::DockBuilderGetNode(Node) != nullptr)
            {
                KeptNode = Node;
                Tabs.RemoveAt(Index);
                break;
            }
        }
        if (KeptNode != 0)
        {
            ImGui::DockBuilderDockWindow(GetWindowName(Panel.Desc).GetCStr(), KeptNode);
        }
        else if (Panel.Desc.DefaultDock != EUIDock::Floating)
        {
            ImGui::DockBuilderDockWindow(GetWindowName(Panel.Desc).GetCStr(), EnsureDockNode(DockSpaceId, Panel.Desc.DefaultDock));
        }
    }

    for (const auto& [Id, Dock] : PendingMoves)
    {
        const FUIPanel* const Panel = FindPanel(Id);
        if (Panel == nullptr)
        {
            continue;
        }
        Panels.SetOpen(Id, true);
        PanelsToFocus.Add(Id);
        if (Dock != EUIDock::Floating)
        {
            ImGui::DockBuilderDockWindow(GetWindowName(Panel->Desc).GetCStr(), EnsureDockNode(DockSpaceId, Dock));
            continue;
        }

        // Float a little below where the panel was, or in the middle of the window
        const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
        const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
        const FVector2 Size{360.0f, 260.0f};
        FVector2 Position = FUIImGui::FromVec2(Viewport->WorkSize) / GetScale() * 0.5f - Size * 0.5f;
        if (Window != nullptr)
        {
            Position = FUIImGui::FromVec2(ImVec2(Window->Pos.x - Viewport->Pos.x, Window->Pos.y - Viewport->Pos.y)) / GetScale() + FVector2{24.0f, 24.0f};
        }
        PendingFloating.Add(Id, FUILayoutFloating{Id, Position, Size});
    }
    PendingMoves.Clear();
}

void MUIContext::UpdateLayoutModified()
{
    // Docking settles over the first frames after a build; the shape after that is the layout as chosen
    ++FramesSinceLayoutBuilt;
    ImGuiIO& Io = ImGui::GetIO();
    const bool bTreeChanged = Io.WantSaveIniSettings;
    Io.WantSaveIniSettings = false;
    if (FramesSinceLayoutBuilt < 3)
    {
        return;
    }
    if (LayoutBaseline.IsEmpty())
    {
        LayoutBaseline = GetLayoutShape();
        return;
    }
    if (bTreeChanged || Panels.GetRevision() != SavedPanelRevision)
    {
        // Sizes are saved too, but they do not make the layout modified
        bSettingsDirty = true;
        if (!bLayoutModified && GetLayoutShape() != LayoutBaseline)
        {
            bLayoutModified = true;
        }
    }
}

void MUIContext::DrawTabMenu(const FUIPanel& Panel)
{
    // Right after Begin, the last item is the panel's tab or title bar. The menu's window takes the border while it begins
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Style.Colors.PopupLine));
    const bool bMenuOpen = ImGui::BeginPopupContextItem("##TabMenu");
    ImGui::PopStyleColor();
    if (!bMenuOpen)
    {
        return;
    }
    const FString Id = Panel.Desc.Id;
    const TOptional<EUIDock> Dock = GetPanelDock(Panel.Desc);
    const ImGuiID DockId = ImGui::GetWindowDockID();
    const ImGuiDockNode* const DockNode = ImGui::GetWindowDockNode();
    const bool bHasOtherTabs = DockNode != nullptr && DockNode->Windows.Size > 1;
    const auto IsAt = [&Dock](std::initializer_list<EUIDock> Places)
    {
        for (const EUIDock Place : Places)
        {
            if (Dock.IsSet() && Dock.GetValue() == Place)
            {
                return true;
            }
        }
        return false;
    };

    {
        const SUIFontScope Scope(EUIFont::Small);
        SUI::Text(Panel.Desc.Title, EUITone::Faint);
    }
    if (SUI::MenuItem("Close", "", false, Panel.Desc.bCanClose))
    {
        Panels.SetOpen(Id, false);
    }
    if (SUI::MenuItem("Close Other Tabs", "", false, bHasOtherTabs))
    {
        for (const FUIPanel& Other : Panels.GetPanels())
        {
            const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Other.Desc).GetCStr());
            if (Other.Desc.Id != Id && Other.bOpen && Other.Desc.bCanClose && Window != nullptr && Window->DockId == DockId)
            {
                Panels.SetOpen(Other.Desc.Id, false);
            }
        }
    }
    SUI::Separator();
    if (SUI::MenuItem("Move to Left", "", false, !IsAt({EUIDock::Left})))
    {
        MovePanel(Id, EUIDock::Left);
    }
    if (SUI::MenuItem("Move to Right", "", false, !IsAt({EUIDock::Right, EUIDock::RightBottom})))
    {
        MovePanel(Id, EUIDock::RightBottom);
    }
    if (SUI::MenuItem("Move to Bottom", "", false, !IsAt({EUIDock::Bottom})))
    {
        MovePanel(Id, EUIDock::Bottom);
    }
    if (SUI::MenuItem("Float", "", false, !IsAt({EUIDock::Floating})))
    {
        MovePanel(Id, EUIDock::Floating);
    }
    SUI::Separator();
    if (SUI::MenuItem("Reset to Default Place", "", false, !IsAt({Panel.Desc.DefaultDock})))
    {
        MovePanel(Id, Panel.Desc.DefaultDock);
    }
    ImGui::EndPopup();
}

void MUIContext::DrawSaveLayoutDialog()
{
    static constexpr const char* DialogName = "Save Layout as";
    if (bSaveLayoutDialogRequested)
    {
        ImGui::OpenPopup(DialogName);
        bSaveLayoutDialogRequested = false;
        bSaveLayoutDialogOpen = true;
    }
    if (!bSaveLayoutDialogOpen)
    {
        return;
    }

    if (!SUI::BeginDialog(DialogName))
    {
        bSaveLayoutDialogOpen = false;
        return;
    }

    // A compact dialog: the title, the name (red with the reason when it cannot be saved), and the keys and buttons
    SUI::Heading("Save Layout as");
    if (ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
        SaveLayoutError.Clear();
    }
    SUI::SetNextWidth(SUI::Scaled(SUI::DialogWidth * 0.75f));
    if (SUI::TextField("LayoutName", SaveLayoutName, "Name", EUIFont::Text, SaveLayoutError.IsEmpty() ? EUITone::Normal : EUITone::Error))
    {
        SaveLayoutError.Clear();
    }
    if (!SaveLayoutError.IsEmpty())
    {
        SUI::TextInFont(SaveLayoutError, EUIFont::Small, EUITone::Error);
    }
    SUI::Space(4.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        SUI::AlignToFields();
        SUI::Text("Enter saves \xC2\xB7 Esc cancels", EUITone::Faint);
    }
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Cancel") + SUI::GetButtonWidth("Save") + SUI::GetItemSpacing().X);
    const bool bCancel = SUI::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
    SUI::SameLine();
    const bool bSave = SUI::Button("Save", EUIButton::Primary) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    if (bCancel)
    {
        bSaveLayoutDialogOpen = false;
        ImGui::CloseCurrentPopup();
    }
    else if (bSave)
    {
        if (const TResult<void> Saved = SaveLayoutAs(SaveLayoutName); Saved.IsError())
        {
            SaveLayoutError = Saved.GetError().Message;
        }
        else
        {
            Notify(EUINotify::Success, FString::Format("Saved \xE2\x80\x9C{}\xE2\x80\x9D to {}.", LayoutName, GetSavedLayoutPath(LayoutName)));
            bSaveLayoutDialogOpen = false;
            ImGui::CloseCurrentPopup();
        }
    }
    SUI::EndDialog();
}

FString MUIContext::GetSavedLayoutPath(FStringView Name) const
{
    // The home folder reads as ~, as people write it
    const FString Path = FPath::Combine(GetSavedLayoutDirectory(), FString::Format("{}.toml", Name));
    const char* const Home = std::getenv("HOME");
    if (Home != nullptr && Home[0] != '\0' && Path.StartsWith(FString::Format("{}/", Home)))
    {
        return FString::Format("~{}", FStringView(Path).RightChop(FStringView(Home).Len()));
    }
    return Path;
}

void MUIContext::BuildLayout(const FUILayout& Layout, uint32 DockSpaceId)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_DockSpace) | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodePos(DockSpaceId, Viewport->WorkPos);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, Viewport->WorkSize);

    DockNodes.Fill(0);
    UnknownTabs.Clear();
    UnknownFloating.Clear();
    PlacedPanels.Clear();
    PendingFloating.Clear();
    PendingMoves.Clear();

    // The panels that the layout names open; the panels it does not name open as their description wants
    Panels.ResetState();
    TArray<FString> ActiveTabs;
    if (!Layout.Nodes.IsEmpty())
    {
        if (IsLayoutNodeUsed(Layout, Layout.Nodes[0].Id))
        {
            BuildLayoutNode(Layout, Layout.Nodes[0].Id, DockSpaceId, ActiveTabs);
        }
        else
        {
            KeepLayoutTabs(Layout, Layout.Nodes[0].Id, DockSpaceId);
        }
    }
    for (const FUILayoutFloating& Floating : Layout.Floating)
    {
        const FUIPanel* const FloatingPanel = FindPanel(Floating.Panel);
        if (FloatingPanel == nullptr)
        {
            UnknownFloating.Add(Floating);
            continue;
        }
        Panels.SetOpen(FloatingPanel->Desc.Id, true);
        PendingFloating.Add(FloatingPanel->Desc.Id, Floating);
        PlacedPanels.Add(FloatingPanel->Desc.Id);
    }

    // A layout that lists which panels are open has the last word, except over panels asked to come to the front
    Panels.LoadState(Layout.Panels);
    for (const FString& Id : PanelsToFocus)
    {
        Panels.SetOpen(Id, true);
    }
    for (const FString& Tab : ActiveTabs)
    {
        if (Panels.IsOpen(Tab))
        {
            PanelsToFocus.Add(Tab);
        }
    }
    ImGui::DockBuilderFinish(DockSpaceId);
}

void MUIContext::BuildLayoutNode(const FUILayout& Layout, int32 NodeId, uint32 DockNode, TArray<FString>& ActiveTabs)
{
    const FUILayoutNode* const Node = FUILayouts::FindNode(Layout, NodeId);
    if (Node == nullptr)
    {
        return;
    }

    if (Node->bSplit)
    {
        const bool bFirstUsed = IsLayoutNodeUsed(Layout, Node->Children[0]);
        const bool bSecondUsed = IsLayoutNodeUsed(Layout, Node->Children[1]);
        if (!bFirstUsed || !bSecondUsed)
        {
            // Only one side has something to show, so it takes the whole space
            BuildLayoutNode(Layout, bFirstUsed ? Node->Children[0] : Node->Children[1], DockNode, ActiveTabs);
            KeepLayoutTabs(Layout, bFirstUsed ? Node->Children[1] : Node->Children[0], DockNode);
            return;
        }

        // A side next to the central area is never thinner than a readable minimum, up to half the space
        const bool bCentralFirst = FUILayouts::ContainsCentral(Layout, Node->Children[0]);
        const bool bCentralSecond = FUILayouts::ContainsCentral(Layout, Node->Children[1]);
        const int32 Axis = Node->Axis == 'X' ? 0 : 1;
        const ImGuiDockNode* const Parent = ImGui::DockBuilderGetNode(DockNode);
        const float Extent = Parent != nullptr ? Parent->Size[Axis] : 0.0f;
        float Ratio = FMath::Clamp(Node->Ratio, 0.05f, 0.95f);
        if (Extent > 0.0f && bCentralFirst != bCentralSecond)
        {
            const float MinShare = FMath::Min((Axis == 0 ? MinSideWidth : MinSideHeight) * GetScale() / Extent, 0.5f);
            Ratio = bCentralFirst ? FMath::Min(Ratio, 1.0f - MinShare) : FMath::Max(Ratio, MinShare);
        }

        // Splitting hands the central area to the side opposite the split direction, so split
        // toward the side that does not hold it
        ImGuiID First = 0;
        ImGuiID Second = 0;
        if (bCentralFirst)
        {
            Second = ImGui::DockBuilderSplitNode(DockNode, Node->Axis == 'X' ? ImGuiDir_Right : ImGuiDir_Down, 1.0f - Ratio, nullptr, &First);
        }
        else
        {
            First = ImGui::DockBuilderSplitNode(DockNode, Node->Axis == 'X' ? ImGuiDir_Left : ImGuiDir_Up, Ratio, nullptr, &Second);
        }
        BuildLayoutNode(Layout, Node->Children[0], First, ActiveTabs);
        BuildLayoutNode(Layout, Node->Children[1], Second, ActiveTabs);
        return;
    }

    for (const EUIDock Dock : Node->Docks)
    {
        DockNodes[static_cast<int32>(Dock)] = DockNode;
    }
    for (const FString& Tab : Node->Tabs)
    {
        const FUIPanel* const Panel = FindPanel(Tab);
        if (Panel == nullptr)
        {
            UnknownTabs.FindOrAdd(DockNode).AddUnique(Tab);
            continue;
        }
        ImGui::DockBuilderDockWindow(GetWindowName(Panel->Desc).GetCStr(), DockNode);
        Panels.SetOpen(Panel->Desc.Id, true);
        PlacedPanels.Add(Panel->Desc.Id);
    }
    if (const FUIPanel* const Active = Node->Active.IsEmpty() ? nullptr : FindPanel(Node->Active))
    {
        ActiveTabs.Add(Active->Desc.Id);
    }
}

void MUIContext::KeepLayoutTabs(const FUILayout& Layout, int32 NodeId, uint32 DockNode)
{
    const FUILayoutNode* const Node = FUILayouts::FindNode(Layout, NodeId);
    if (Node == nullptr)
    {
        return;
    }
    if (Node->bSplit)
    {
        KeepLayoutTabs(Layout, Node->Children[0], DockNode);
        KeepLayoutTabs(Layout, Node->Children[1], DockNode);
        return;
    }
    for (const FString& Tab : Node->Tabs)
    {
        UnknownTabs.FindOrAdd(DockNode).AddUnique(Tab);
    }
}

bool MUIContext::IsLayoutNodeUsed(const FUILayout& Layout, int32 NodeId) const
{
    const FUILayoutNode* const Node = FUILayouts::FindNode(Layout, NodeId);
    if (Node == nullptr)
    {
        return false;
    }
    if (Node->bSplit)
    {
        return IsLayoutNodeUsed(Layout, Node->Children[0]) || IsLayoutNodeUsed(Layout, Node->Children[1]);
    }
    if (Node->bCentral)
    {
        return true;
    }
    return Panels.GetPanels().ContainsByPredicate([Node](const FUIPanel& Panel)
        { return Node->Tabs.Contains(Panel.Desc.Id) || Node->Docks.Contains(Panel.Desc.DefaultDock); });
}

uint32 MUIContext::EnsureDockNode(uint32 DockSpaceId, EUIDock Dock)
{
    const int32 Slot = static_cast<int32>(Dock);
    if (DockNodes[Slot] != 0 && ImGui::DockBuilderGetNode(DockNodes[Slot]) != nullptr)
    {
        return DockNodes[Slot];
    }

    // Right, upper right and lower right share one side until the layout splits it
    if (Dock == EUIDock::RightTop || Dock == EUIDock::RightBottom || Dock == EUIDock::Right)
    {
        for (const EUIDock Side : {EUIDock::RightBottom, EUIDock::Right, EUIDock::RightTop})
        {
            const uint32 Node = DockNodes[static_cast<int32>(Side)];
            if (Node != 0 && ImGui::DockBuilderGetNode(Node) != nullptr)
            {
                DockNodes[Slot] = Node;
                return Node;
            }
        }
    }

    ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(DockSpaceId);
    if (Central == nullptr)
    {
        return DockSpaceId;
    }
    if (Dock == EUIDock::Center)
    {
        DockNodes[Slot] = Central->ID;
        return Central->ID;
    }

    // Each new side takes a readable width from the central area, but never more than half of it
    const float Width = FMath::Max(Central->Size.x, 1.0f);
    const float Height = FMath::Max(Central->Size.y, 1.0f);
    ImGuiDir Direction = ImGuiDir_Right;
    float Share = FMath::Clamp(MinSideWidth * GetScale() / Width, 0.2f, 0.5f);
    if (Dock == EUIDock::Left)
    {
        Direction = ImGuiDir_Left;
    }
    else if (Dock == EUIDock::Bottom)
    {
        Direction = ImGuiDir_Down;
        Share = FMath::Clamp(MinSideHeight * GetScale() / Height, 0.2f, 0.5f);
    }
    ImGuiID Remaining = 0;
    const ImGuiID Node = ImGui::DockBuilderSplitNode(Central->ID, Direction, Share, nullptr, &Remaining);
    DockNodes[Slot] = Node;
    ImGui::DockBuilderFinish(DockSpaceId);
    return Node;
}

FUILayout MUIContext::CaptureLayout() const
{
    const ImGuiDockNode* const Root = ImGui::GetCurrentContext() != nullptr ? ImGui::DockBuilderGetNode(ImHashStr(DockSpaceName)) : nullptr;
    if (!bDockTreeBuilt || Root == nullptr)
    {
        FUILayout Known = KnownLayout.Get(FUILayout());
        Known.Name = LayoutName;
        Known.bModified = bLayoutModified;
        Known.Panels = Panels.SaveState();
        return Known;
    }

    FUILayout Layout;
    Layout.Name = LayoutName;
    Layout.bModified = bLayoutModified;
    TMap<uint32, int32> Leaves;
    (void)CaptureLayoutNode(*Root, Layout, Leaves);

    // Windows rather than registered panels, so panels that unregister before the last save keep their place
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    Layout.Panels = Panels.SaveState();
    for (const ImGuiWindow* const Window : ImGui::GetCurrentContext()->Windows)
    {
        const FStringView Id = GetPanelId(Window->Name);
        if (Id.IsEmpty())
        {
            continue;
        }

        // A closed panel keeps its place in the tree, so it opens there again
        if (!Layout.Panels.Open.Contains(FString(Id)))
        {
            if (const int32* const Leaf = Leaves.Find(Window->DockId))
            {
                Layout.Nodes[*Leaf].Tabs.AddUnique(FString(Id));
            }
            continue;
        }
        if (Window->DockNode == nullptr && Window->DockId == 0 && (Window->Flags & ImGuiWindowFlags_ChildWindow) == 0)
        {
            Layout.Floating.Add({FString(Id),
                {(Window->Pos.x - Viewport->Pos.x) / GetScale(), (Window->Pos.y - Viewport->Pos.y) / GetScale()},
                {Window->Size.x / GetScale(), Window->Size.y / GetScale()}});
        }
    }
    for (const FUILayoutFloating& Floating : UnknownFloating)
    {
        Layout.Floating.Add(Floating);
    }
    return Layout;
}

int32 MUIContext::CaptureLayoutNode(const ImGuiDockNode& Node, FUILayout& Layout, TMap<uint32, int32>& Leaves) const
{
    // Ids follow the order the nodes are visited, root first, so the file stays stable
    const int32 Index = Layout.Nodes.Num();
    const int32 Id = Index + 1;
    Layout.Nodes.Add(FUILayoutNode{.Id = Id});

    if (Node.IsSplitNode())
    {
        // A hidden side keeps the size it was given last, which is the one to restore
        const int32 Axis = Node.SplitAxis == ImGuiAxis_X ? 0 : 1;
        const ImGuiDockNode& FirstNode = *Node.ChildNodes[0];
        const ImGuiDockNode& SecondNode = *Node.ChildNodes[1];
        const bool bBothVisible = FirstNode.IsVisible && SecondNode.IsVisible;
        const float FirstSize = bBothVisible ? FirstNode.Size[Axis] : FirstNode.SizeRef[Axis];
        const float SecondSize = bBothVisible ? SecondNode.Size[Axis] : SecondNode.SizeRef[Axis];
        const int32 First = CaptureLayoutNode(FirstNode, Layout, Leaves);
        const int32 Second = CaptureLayoutNode(SecondNode, Layout, Leaves);
        FUILayoutNode& Split = Layout.Nodes[Index];
        Split.bSplit = true;
        Split.Axis = Axis == 0 ? 'X' : 'Y';
        Split.Ratio = FirstSize + SecondSize > 0.0f ? FirstSize / (FirstSize + SecondSize) : 0.5f;
        Split.Children[0] = First;
        Split.Children[1] = Second;
        return Id;
    }

    Leaves.Add(Node.ID, Index);
    FUILayoutNode& Leaf = Layout.Nodes[Index];
    Leaf.bCentral = Node.IsCentralNode();
    if (Node.TabBar != nullptr)
    {
        for (const ImGuiTabItem& Tab : Node.TabBar->Tabs)
        {
            if (Tab.Window != nullptr && !GetPanelId(Tab.Window->Name).IsEmpty())
            {
                Leaf.Tabs.Add(FString(GetPanelId(Tab.Window->Name)));
            }
        }
    }
    for (const ImGuiWindow* const Window : Node.Windows)
    {
        if (!GetPanelId(Window->Name).IsEmpty())
        {
            Leaf.Tabs.AddUnique(FString(GetPanelId(Window->Name)));
        }
    }
    if (Node.VisibleWindow != nullptr && Leaf.Tabs.Num() > 1)
    {
        Leaf.Active = FString(GetPanelId(Node.VisibleWindow->Name));
    }
    if (const TArray<FString>* const Unknown = UnknownTabs.Find(Node.ID))
    {
        for (const FString& Tab : *Unknown)
        {
            Leaf.Tabs.AddUnique(Tab);
        }
    }
    for (int32 Slot = 0; Slot < DockNodes.Num(); ++Slot)
    {
        if (DockNodes[Slot] == Node.ID)
        {
            Leaf.Docks.Add(static_cast<EUIDock>(Slot));
        }
    }
    return Id;
}

FString MUIContext::GetLayoutShape() const
{
    const FUILayout Layout = CaptureLayout();
    FString Shape;
    for (const FUILayoutNode& Node : Layout.Nodes)
    {
        if (Node.bSplit)
        {
            Shape += FString::Format("{}:{}{},{};", Node.Id, Node.Axis, Node.Children[0], Node.Children[1]);
        }
        else
        {
            Shape += FString::Format("{}:[{}];", Node.Id, FString::Join(Node.Tabs, ","));
        }
    }
    TArray<FString> FloatingIds;
    for (const FUILayoutFloating& Floating : Layout.Floating)
    {
        FloatingIds.Add(Floating.Panel);
    }
    FloatingIds.Sort();
    Shape += FString::Format("F[{}];O[{}]", FString::Join(FloatingIds, ","), FString::Join(Layout.Panels.Open, ","));
    return Shape;
}

TOptional<EUIDock> MUIContext::GetPanelDock(const FUIPanelDesc& Desc) const
{
    const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Desc).GetCStr());
    if (Window == nullptr)
    {
        return {};
    }
    if (Window->DockNode == nullptr && Window->DockId == 0)
    {
        return EUIDock::Floating;
    }
    for (int32 Slot = 0; Slot < DockNodes.Num(); ++Slot)
    {
        if (DockNodes[Slot] != 0 && DockNodes[Slot] == Window->DockId)
        {
            return static_cast<EUIDock>(Slot);
        }
    }
    return {};
}

TResult<FUILayout> MUIContext::FindLayout(FStringView Name) const
{
    for (const FStringView Preset : FUIPresetLayouts::GetNames())
    {
        if (Preset.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return FUILayouts::Parse(FUIPresetLayouts::GetText(Preset), FString::Format("{} (preset)", Preset));
        }
    }

    const FString Directory = GetSavedLayoutDirectory();
    const FString File = FPath::Combine(Directory, FString::Format("{}.toml", Name));
    if (Directory.IsEmpty() || !FFileSystem::IsFile(File))
    {
        return MakeError("There is no layout named '{}'.", Name);
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return FUILayouts::Parse(Text.GetValue(), File);
}

FString MUIContext::GetSavedLayoutDirectory() const
{
    if (SettingsPath.IsEmpty())
    {
        return FString();
    }
    return FPath::Combine(FPath::GetDirectory(SettingsPath), FPath::GetBaseFileName(SettingsPath));
}

void MUIContext::SaveSettings()
{
    bSettingsDirty = false;
    SecondsDirty = 0.0f;
    if (SettingsPath.IsEmpty())
    {
        return;
    }

    const FUILayout Layout = CaptureLayout();
    KnownLayout = Layout;
    if (const TResult<void> Created = FFileSystem::CreateDirectories(FPath::GetDirectory(SettingsPath)); Created.IsError())
    {
        FLog::Warning(LogUI, "{}", Created.GetError().Message);
        return;
    }
    if (const TResult<void> Saved = FFileSystem::WriteTextFile(SettingsPath, FUILayouts::ToToml(Layout)); Saved.IsError())
    {
        FLog::Warning(LogUI, "{}", Saved.GetError().Message);
        return;
    }
    SavedPanelRevision = Panels.GetRevision();
}

bool MUIContext::IsPanelShown(FStringView Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || !Panel->bOpen)
    {
        return false;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
    return Window != nullptr && (Window->DockIsActive ? Window->DockTabIsVisible : Window->Active);
}

FString MUIContext::GetWindowName(const FUIPanelDesc& Desc)
{
    // The part after ### is the window's identity, so the title before it may change, as a count does
    const int32 Count = Desc.GetCount ? Desc.GetCount() : 0;
    return Count > 0 ? FString::Format("{}  {}###{}", Desc.Title, Count, Desc.Id) : FString::Format("{}###{}", Desc.Title, Desc.Id);
}

FStringView MUIContext::GetPanelId(FStringView WindowName)
{
    const int32 Separator = WindowName.Find("###");
    return Separator == IndexNone ? FStringView() : WindowName.RightChop(Separator + 3);
}

FVector2 SUI::GetCentralPosition()
{
    const MUIContext& Context = MUIContext::Get();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(ImHashStr(DockSpaceName)))
        {
            return FUIImGui::FromVec2(Central->Pos);
        }
    }
    return GetWorkPosition();
}

FVector2 SUI::GetCentralSize()
{
    const MUIContext& Context = MUIContext::Get();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(ImHashStr(DockSpaceName)))
        {
            return FUIImGui::FromVec2(Central->Size);
        }
    }
    return GetWorkSize();
}
