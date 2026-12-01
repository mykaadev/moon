#pragma once

#include "CoreMinimal.h"
#include "UI/UILayout.h"
#include "UI/UIPanels.h"
#include "UI/UIStyle.h"
#include "UI/UITypes.h"

// The UI layer of one application: its style, its fonts, its panels and their layout, and
// its notifications. The application creates it right after the ImGui context and destroys
// it before; every SUI widget then draws with it
//
//     Application.GetUI().SetStyle(FUIStyle::Make(EUIDensity::Comfortable));
//     Application.GetUI().Notify(EUINotify::Success, "Project created.");
//     Application.GetUI().GetPanels().Register({.Id = "MyGame.Stats", .Title = "Stats", .Draw = ...});
//     Application.GetUI().ApplyLayout("Debug");
//
// Owner of:   the style, the fonts in the ImGui font atlas, the panel registry, the dock layout, the open notifications
// Writes:     SetStyle, SetDisplayScale, GetPanels, SetPanelsVisible, FocusPanel, MovePanel, ApplyLayout, ResetLayout, SaveLayoutAs, SetSettingsFile, Notify
// Reads:      GetStyle, GetScale, ArePanelsVisible, IsPanelInFront, GetLayoutName, IsLayoutModified, GetLayoutNames
// Events:     none
// Uses:       Core, the ImGui context
// Saved:      the layout file of the application (where panels are, which are open) and the layouts the user saves
class SUIContext final
{
public: // Functions
    /** Loads the fonts into the current ImGui context and applies Style. Fails when no ImGui context exists */
    [[nodiscard]] static TResult<TUniquePtr<SUIContext>> Create(const FUIStyle& Style, float DisplayScale);

    /** Saves the layout and detaches from the ImGui context */
    ~SUIContext();

    SUIContext(const SUIContext&) = delete;
    SUIContext& operator=(const SUIContext&) = delete;

    /** Changes the look, for example the density or the user's scale */
    void SetStyle(const FUIStyle& InStyle);

    /** Changes the display scale, for example when the window moves to another monitor */
    void SetDisplayScale(float InDisplayScale);

    /** The look in use */
    [[nodiscard]] const FUIStyle& GetStyle() const { return Style; }

    /** Pixels for each design pixel: the display scale times the user's scale */
    [[nodiscard]] float GetScale() const { return DisplayScale * Style.Scale; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] SUIPanelRegistry& GetPanels() { return Panels; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] const SUIPanelRegistry& GetPanels() const { return Panels; }

    /** Shows or hides all panels at once, for example with a developer key */
    void SetPanelsVisible(bool bVisible);

    /** True while the panels are shown */
    [[nodiscard]] bool ArePanelsVisible() const { return bPanelsVisible; }

    /** Opens the panel Id and brings it to the front of its dock, in the next frame */
    void FocusPanel(FStringView Id);

    /** Draws the content of the registered panel Id into the current window, as a drawer that shows several panels does. False when there is no such panel */
    bool DrawPanelContent(FStringView Id);

    /** True when the panel Id is open and shown: its tab is the front one, or it floats */
    [[nodiscard]] bool IsPanelInFront(FStringView Id) const;

    /** Moves the panel Id to Dock in the next frame; EUIDock::Floating takes it out of its dock */
    void MovePanel(FStringView Id, EUIDock Dock);

    /** Switches to the preset or saved layout Name, in the next frame */
    void ApplyLayout(FStringView Name);

    /** Switches back to the default layout, in the next frame */
    void ResetLayout();

    /** Sets the layout that the panels start with when the user has none, and that ResetLayout brings back */
    void SetDefaultLayout(FStringView Name) { DefaultLayoutName = FString(Name); }

    /** The layout that the panels start with, and that ResetLayout brings back */
    [[nodiscard]] const FString& GetDefaultLayout() const { return DefaultLayoutName; }

    /** Saves the current layout under Name, for the user, and switches to it */
    TResult<void> SaveLayoutAs(FStringView Name);

    /** The name of the layout in use */
    [[nodiscard]] const FString& GetLayoutName() const { return LayoutName; }

    /** True when the user changed the layout after choosing it */
    [[nodiscard]] bool IsLayoutModified() const { return bLayoutModified; }

    /** The engine's preset layouts, then the user's saved layouts */
    [[nodiscard]] TArray<FString> GetLayoutNames() const;

    /** True when Name is one of the engine's preset layouts */
    [[nodiscard]] static bool IsPresetLayout(FStringView Name);

    /** Asks for a name and saves the current layout under it; the dialog shows in the next frame */
    void OpenSaveLayoutDialog();

    /** Reads the layout from Path when the file exists, and writes it there when it changes and when the context is destroyed. Saved layouts go in a folder beside it */
    TResult<void> SetSettingsFile(FStringView Path);

    /** Shows a short message in the corner of the window for a few seconds */
    void Notify(EUINotify Kind, FStringView Text);

    /** Draws the panels, the dialogs and the notifications above everything else, and saves the layout when it changed. The application calls it once per frame, after its client */
    void DrawOverlays();

private:
    // The widgets read the fonts, the style and the panels
    friend class SUI;

    /** One notification on screen */
    struct FNotification final
    {
        /** The kind, which picks the icon and color */
        EUINotify Kind = EUINotify::Info;

        /** The message */
        FString Text;

        /** Seconds left on screen */
        float TimeLeft = 0.0f;
    };

    /** Constructor */
    SUIContext(const FUIStyle& InStyle, float InDisplayScale);

    /** Writes the style into the ImGui style */
    void ApplyStyle();

    /** The context of the current ImGui context. Checks that one exists */
    [[nodiscard]] static SUIContext& Get();

    /** The ImGui font of Font. The ImGui font atlas owns it */
    [[nodiscard]] struct ImFont* GetFont(EUIFont Font) const;

    /** The size to draw Font at, in pixels before scaling */
    [[nodiscard]] float GetFontSize(EUIFont Font) const;

    /** The registered panel Id, or null */
    [[nodiscard]] const FUIPanel* FindPanel(FStringView Id) const;

    /** Draws the dock space and the open panels */
    void DrawPanels();

    /** Docks the panels that the layout does not place and runs the moves asked for since the last frame */
    void PlacePanels(uint32 DockSpaceId);

    /** Marks the layout as modified when the user changed what it shows */
    void UpdateLayoutModified();

    /** Draws the menu of a panel's tab: close, move, float */
    void DrawTabMenu(const FUIPanel& Panel);

    /** Draws the dialog of Save Layout as, while it is open */
    void DrawSaveLayoutDialog();

    /** Where the saved layout Name is written, with the home folder as ~ */
    [[nodiscard]] FString GetSavedLayoutPath(FStringView Name) const;

    /** The tone of a notification's dot */
    [[nodiscard]] static EUITone GetNotifyTone(EUINotify Kind);

    /** Builds the dock tree of Layout, and opens and places its panels */
    void BuildLayout(const FUILayout& Layout, uint32 DockSpaceId);

    /** Builds the node NodeId of Layout into the dock node DockNode. Adds the front tabs to ActiveTabs */
    void BuildLayoutNode(const FUILayout& Layout, int32 NodeId, uint32 DockNode, TArray<FString>& ActiveTabs);

    /** Keeps the tab ids below the node NodeId of Layout with DockNode, for a part of the tree that is not built */
    void KeepLayoutTabs(const FUILayout& Layout, int32 NodeId, uint32 DockNode);

    /** True when the node NodeId of Layout holds something to show: the central area, a registered panel, or a dock that a registered panel wants */
    [[nodiscard]] bool IsLayoutNodeUsed(const FUILayout& Layout, int32 NodeId) const;

    /** The dock node for Dock, made by splitting the central area when the layout has none */
    [[nodiscard]] uint32 EnsureDockNode(uint32 DockSpaceId, EUIDock Dock);

    /** The layout as the user sees it now, from the dock tree, or the last known layout when the tree does not exist */
    [[nodiscard]] FUILayout CaptureLayout() const;

    /** Adds the dock node Node and the nodes below it to Layout, and returns its id. Maps dock node ids to node indices in Leaves */
    int32 CaptureLayoutNode(const struct ImGuiDockNode& Node, FUILayout& Layout, TMap<uint32, int32>& Leaves) const;

    /** What the layout shows, without sizes: the splits, the tabs, the floating panels and the open panels */
    [[nodiscard]] FString GetLayoutShape() const;

    /** The dock position that the panel is in now, Floating when it floats, or empty when it is elsewhere */
    [[nodiscard]] TOptional<EUIDock> GetPanelDock(const FUIPanelDesc& Desc) const;

    /** The preset or saved layout Name */
    [[nodiscard]] TResult<FUILayout> FindLayout(FStringView Name) const;

    /** The folder of the user's saved layouts, or empty when layouts are not kept */
    [[nodiscard]] FString GetSavedLayoutDirectory() const;

    /** Writes the layout file, when there is one */
    void SaveSettings();

    /** The ImGui window name of a panel: its title, and its id after "###" so that renaming keeps its place */
    [[nodiscard]] static FString GetWindowName(const FUIPanelDesc& Desc);

    /** The panel id in an ImGui window name, or empty when the window is not a panel */
    [[nodiscard]] static FStringView GetPanelId(FStringView WindowName);

private: // Variables
    /** Seconds that a notification stays on screen */
    static constexpr float NotificationSeconds = 4.0f;

    /** Seconds that an error notification stays on screen */
    static constexpr float ErrorNotificationSeconds = 8.0f;

    /** The most notifications on screen at once */
    static constexpr int32 MaxNotifications = 4;

    /** Seconds to wait after a change before the layout file is written */
    static constexpr float SaveDelaySeconds = 1.0f;

    /** The narrowest a column beside the central area gets when a layout is built, in design pixels */
    static constexpr float MinSideWidth = 280.0f;

    /** The lowest a row above or below the central area gets when a layout is built, in design pixels */
    static constexpr float MinSideHeight = 160.0f;

    /** The look in use */
    FUIStyle Style;

    /** Pixels for each design pixel on the current display */
    float DisplayScale = 1.0f;

    /** Body text, with the icons merged in. The ImGui font atlas owns it */
    struct ImFont* TextFont = nullptr;

    /** Semibold text, with the icons merged in. The ImGui font atlas owns it */
    struct ImFont* StrongFont = nullptr;

    /** Monospace text. The ImGui font atlas owns it */
    struct ImFont* MonoFont = nullptr;

    /** The open notifications, oldest first */
    TArray<FNotification> Notifications;

    /** The panels that the UI draws */
    SUIPanelRegistry Panels;

    /** True while the panels are shown */
    bool bPanelsVisible = true;

    /** The layout to build in the next frame that draws panels */
    TOptional<FUILayout> PendingLayout;

    /** The layout as last read or saved, which is saved again while the dock tree does not exist */
    TOptional<FUILayout> KnownLayout;

    /** The shape of the layout right after it was built, to tell when the user changes it */
    FString LayoutBaseline;

    /** True once the dock tree has been built in this session */
    bool bDockTreeBuilt = false;

    /** The name of the layout in use */
    FString LayoutName = "Default";

    /** The layout that the panels start with, and that ResetLayout brings back */
    FString DefaultLayoutName = "Default";

    /** True when the user changed the layout after choosing it */
    bool bLayoutModified = false;

    /** Frames since a layout was built; changes right after building are not the user's */
    int32 FramesSinceLayoutBuilt = 0;

    /** The layout file, or empty when the layout is not kept */
    FString SettingsPath;

    /** True when the layout file is out of date */
    bool bSettingsDirty = false;

    /** Seconds since the layout file went out of date */
    float SecondsDirty = 0.0f;

    /** The panel revision that the layout file has */
    uint64 SavedPanelRevision = 0;

    /** The dock node of each dock position in the current layout, or 0 */
    TStaticArray<uint32, 7> DockNodes;

    /** Panel ids that the current layout names but no panel has, by the dock node they belong to, kept for saving */
    TMap<uint32, TArray<FString>> UnknownTabs;

    /** Floating panels that the current layout names but no panel has, kept for saving */
    TArray<FUILayoutFloating> UnknownFloating;

    /** Ids of the panels that the layout has placed */
    TSet<FString> PlacedPanels;

    /** Ids of the panels to bring to the front in the next frame */
    TSet<FString> PanelsToFocus;

    /** Panels to move in the next frame, and where to */
    TMap<FString, EUIDock> PendingMoves;

    /** Floating panels to place in the next frame, by panel id */
    TMap<FString, FUILayoutFloating> PendingFloating;

    /** True while the Save Layout as dialog is open */
    bool bSaveLayoutDialogOpen = false;

    /** True when the dialog must open in the next frame */
    bool bSaveLayoutDialogRequested = false;

    /** The name typed into the Save Layout as dialog */
    FString SaveLayoutName;

    /** Why the last Save of the dialog failed, shown under the name, or empty */
    FString SaveLayoutError;
};
