#pragma once

#include "CoreMinimal.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIDockTree.h"
#include "UI/Data/FUIFont.h"
#include "UI/Data/FUILayout.h"
#include "UI/Data/FUINotifyAction.h"
#include "UI/Data/FUIStyle.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/MUIWidgetRecorder.h"
#include "UI/UITypes.h"

// The UI layer of one application: its style, its fonts, its panels and their layout, and
// its notifications, over the ImGui context it owns; every SUI widget draws with it
//
//     Application.GetUI().SetDensity(EUIDensity::Comfortable);
//     Application.GetUI().Notify(EUINotify::Success, "Project created.");
//     FUIPanelDesc Stats("MyGame.Stats", "Stats");
//     Stats.Draw = ...;
//     Application.GetUI().GetPanels().Register(Stats);
//     Application.GetUI().ApplyLayout("Debug");
class MUIContext final
{
public: // Functions
    /**
     * Creates the ImGui context, which listens to the events of Window at its UI scale, draws the panels of Panels, loads
     * the fonts, registers the UI's own settings (ui.Density and ui.Scale) in Settings, and applies the style they ask
     * for. Settings, Panels and Window must outlive the context
     */
    [[nodiscard]] static TResult<TUniquePtr<MUIContext>> Create(class MSettings& Settings, MUIPanelRegistry& Panels,
        class MWindow& Window);

    /** Saves the layout, removes the UI's settings, stops listening to the window and destroys the ImGui context. The renderer stops drawing the UI first */
    ~MUIContext();

    MUIContext(const MUIContext&) = delete;
    MUIContext& operator=(const MUIContext&) = delete;

    /** Changes the look for this run only, for example in a test; the user's choices go through SetDensity and SetScale */
    void SetStyle(const FUIStyle& InStyle);

    /** Uses Density from now on, and keeps it as the user's choice */
    void SetDensity(EUIDensity Density);

    /** Uses the user's scale Scale (one of FUIStyles::GetScales) from now on, and keeps it as the user's choice */
    void SetScale(float Scale);

    /** Changes the display scale, for example when the window moves to another monitor */
    void SetDisplayScale(float InDisplayScale);

    /** The look in use */
    [[nodiscard]] const FUIStyle& GetStyle() const { return Style; }

    /** Pixels for each design pixel: the display scale times the user's scale */
    [[nodiscard]] float GetScale() const { return DisplayScale * Style.Scale; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] MUIPanelRegistry& GetPanels() { return Panels; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] const MUIPanelRegistry& GetPanels() const { return Panels; }

    /** The recorder of the widgets drawn, which the UI inspector starts while it is open */
    [[nodiscard]] MUIWidgetRecorder& GetRecorder() { return Recorder; }

    /** The context of the current ImGui context, or null in a program that draws no UI */
    [[nodiscard]] static MUIContext* FindCurrent();

    /** Shows or hides all panels at once, for example with a developer key; while the panels are kept
     *  shown, a call to hide them does nothing */
    void SetPanelsVisible(bool bVisible);

    /** Keeps the panels shown whatever asks to hide them, for a program whose panels are its whole
     *  window, such as an editor with a game running inside it */
    void KeepPanelsShown(bool bKeep);

    /** True while the panels are shown */
    [[nodiscard]] bool ArePanelsVisible() const { return bPanelsVisible; }

    /** Opens the panel Id and brings it to the front of its dock, in the next frame; opening it does not modify the layout */
    void FocusPanel(FName Id);

    /** True while the panel Id is open and can be seen: the front tab of its stack, or a window of its own */
    [[nodiscard]] bool IsPanelShown(FName Id) const;

    /** True when the panel Id is open and shown: its tab is the front one, or it floats */
    [[nodiscard]] bool IsPanelInFront(FName Id) const;

    /** The panel in front of the dock that holds the panel Id, or empty when Id floats or is in front itself */
    [[nodiscard]] FName FindPanelInFrontOf(FName Id) const;

    /** The corner and size of the panel Id as last drawn, in pixels of the frame; false while it is not shown */
    [[nodiscard]] bool FindPanelArea(FName Id, FVector2& OutPosition, FVector2& OutSize) const;

    /** Moves the panel Id to Dock in the next frame; EUIDock::Floating takes it out of its dock */
    void MovePanel(FName Id, EUIDock Dock);

    /** Switches to the preset or saved layout Name, in the next frame */
    void ApplyLayout(FStringView Name);

    /** Switches back to the default layout, in the next frame */
    void ResetLayout();

    /** Sets the layout that the panels start with when the user has none, and that ResetLayout brings back */
    void SetDefaultLayout(FStringView Name) { DefaultLayoutName = FString(Name); }

    /** Applies the panel options of CommandLine: -Layout=Insights shows the panels with that layout, -ShowPanels=Debug.Insights,MyGame.Player shows them with those open and in front */
    void ApplyCommandLine(const class MCommandLine& CommandLine);

    /** The layout that the panels start with, and that ResetLayout brings back */
    [[nodiscard]] const FString& GetDefaultLayout() const { return DefaultLayoutName; }

    /** Saves the current layout under Name, for the user, and switches to it */
    TResult<void> SaveLayoutAs(FStringView Name);

    /** The name of the layout in use */
    [[nodiscard]] const FString& GetLayoutName() const { return CurrentLayout.Name; }

    /** True when the user changed the layout after choosing it */
    [[nodiscard]] bool IsLayoutModified() const { return CurrentLayout.bModified; }

    /** The engine's preset layouts, then the user's saved layouts */
    [[nodiscard]] TArray<FString> GetLayoutNames() const;

    /** Asks for a name and saves the current layout under it; the dialog shows in the next frame */
    void OpenSaveLayoutDialog();

    /** Reads the layout from Path when the file exists, and writes it there when it changes and when the context is destroyed. Saved layouts go in a folder beside it */
    TResult<void> SetSettingsFile(FStringView Path);

    /** Shows a short message in the corner of the window for a few seconds; one with the button Action stays longer, and while the mouse is on it */
    void Notify(EUINotify Type, FStringView Text, FUINotifyAction Action = FUINotifyAction());

    /** Starts the UI's frame, before anything builds its windows */
    void BeginFrame();

    /** Draws the panels, the dialogs and the notifications above everything else, saves the layout when it changed, and ends the frame. Returns what the renderer draws */
    [[nodiscard]] struct ImDrawData* EndFrame();

    /** Where the panel Id begins, in window points, for an automated run's click inside it; unset while it does not show */
    [[nodiscard]] TOptional<FVector2> FindPanelOrigin(FName Id) const;

    /** Moves the UI's mouse to Position, in window points, as an automated run's click does */
    void AddMousePosition(FVector2 Position);

    /** Presses or lets go of the UI's left or right mouse button, as an automated run's click does */
    void AddMouseButton(bool bRight, bool bDown);

    /** The font of the TrueType file Path, added to the font atlas the first time; an empty font when the file cannot be read */
    [[nodiscard]] FUIFont FindOrAddFont(FStringView Path);

    /** One of the tools' fonts, for drawing with a canvas */
    [[nodiscard]] FUIFont GetToolFont(EUIFont Font) const { return FUIFont(GetFont(Font)); }

private: // Functions
    // The widgets read the fonts, the style and the panels
    friend class SUI;

    // The dialog and the notifications read and change the layout and notification state
    friend class SUIOverlays;

    /** One notification on screen */
    struct FNotification final
    {
        /** The type, which picks the icon and color */
        EUINotify Type = EUINotify::Info;

        /** The message */
        FString Text;

        /** Its button, if it has one */
        FUINotifyAction Action;

        /** Seconds left on screen */
        float TimeLeft = 0.0f;
    };

    /** Constructor */
    MUIContext(class MSettings& InSettings, MUIPanelRegistry& InPanels, float InDisplayScale);

    /** Hands a platform event, such as a key or a click, to the UI; mouse motion waits while the window holds the mouse, so a drag stays on what it began on */
    void OnWindowEvent(const union SDL_Event& Event);

    /** Draws the panels, the dialogs and the notifications above everything else, and saves the layout when it changed */
    void DrawOverlays();

    /** Writes the layout file a moment after the last change, not on every frame of a drag */
    void SaveSettingsWhenSettled();

    /** Counts down the notifications' time on screen and removes those whose time is up */
    void ExpireNotifications();

    /** Registers ui.Density and ui.Scale; a change to either, from any layer, changes the look */
    void RegisterSettings();

    /** The style that the settings ask for */
    [[nodiscard]] FUIStyle MakeSettingsStyle() const;

    /** Sets the user's value of the setting Name, and saves the user's settings file when there is one */
    void SetUserValue(FStringView Name, FStringView Value);

    /** Writes the style, at the current scale, into the ImGui style */
    void ApplyStyle();

    /** The context of the current ImGui context. Checks that one exists */
    [[nodiscard]] static MUIContext& GetCurrent();

    /** The ImGui font of Font. The ImGui font atlas owns it */
    [[nodiscard]] struct ImFont* GetFont(EUIFont Font) const;

    /** The size to draw Font at, in pixels before scaling */
    [[nodiscard]] float GetFontSize(EUIFont Font) const;

    /** The registered panel Id, or null */
    [[nodiscard]] const FUIPanel* FindPanel(FName Id) const;

    /** Draws the dock space and the open panels */
    void DrawPanels();

    /** Builds the layout asked for since the last frame, or the default layout in the first frame */
    void BuildPendingLayout(uint32 DockSpaceId);

    /** Draws the open panel Panel in its window */
    void DrawPanel(const FUIPanel& Panel);

    /** Places the next window where the layout floats the panel Desc, once */
    void PlaceFloatingPanel(const FUIPanelDesc& Desc);

    /** Docks the panels that the layout does not place and runs the moves asked for since the last frame */
    void PlacePanels(uint32 DockSpaceId);

    /** Docks each panel that no layout has placed yet where the layout keeps its id, or else at its default dock */
    void PlaceNewPanels(uint32 DockSpaceId);

    /** When the panel Desc is about to appear in a dock without anyone asking for it, such as a game's panel at Play, notes
     *  the tab that shows there, which stays in front */
    void NoteFrontTab(const FUIPanelDesc& Desc);

    /** Shows the noted tab again, which the panel Desc took the front from when its own tab was made */
    void StayBehind(const FUIPanelDesc& Desc);

    /** The live dock node where the layout keeps the id of the panel Desc, taken out of the unknown tabs, or 0 */
    [[nodiscard]] uint32 TakeKeptNode(const FUIPanelDesc& Desc);

    /** Where the panel Desc floats when moved out of its dock, in design pixels: a little below where it was, or centered for Size */
    [[nodiscard]] FVector2 GetFloatPosition(const FUIPanelDesc& Desc, FVector2 Size) const;

    /** Marks the layout as modified when the user changed what it shows */
    void UpdateLayoutModified();

    /** Draws the menu of a panel's tab: close, move, float */
    void DrawTabMenu(const FUIPanel& Panel);

    /** Closes the open panels that can close in the dock node DockId, except the panel Id */
    void CloseOtherTabs(FName Id, uint32 DockId);

    /** Saves the layout under the typed name and reports it. On failure keeps the reason to show and returns false */
    [[nodiscard]] bool SaveTypedLayout();

    /** Builds the dock tree of Layout, and opens and places its panels */
    void BuildLayout(const FUILayout& Layout, uint32 DockSpaceId);

    /** The layout as the user sees it now, from the dock tree, or the last known layout when the tree does not exist */
    [[nodiscard]] FUILayout CaptureLayout() const;

    /** The dock position that the panel is in now, Floating when it floats, or empty when it is elsewhere */
    [[nodiscard]] TOptional<EUIDock> GetPanelDock(const FUIPanelDesc& Desc) const;

    /** The folder of the user's saved layouts, or empty when layouts are not kept */
    [[nodiscard]] FString GetSavedLayoutDirectory() const;

    /** Writes the layout file, when there is one */
    void SaveSettings();

    /** The ImGui id of the dock space that holds the panels */
    [[nodiscard]] static uint32 GetDockSpaceId();

private: // Variables
    /** The ImGui context, which the UI context creates and destroys */
    struct ImGuiContext* ImGuiState = nullptr;

    /** The window whose events ImGui reads; null until it starts reading them */
    class MWindow* PlatformWindow = nullptr;

    /** The id of the context's listener on the window's events */
    uint32 EventListenerId = 0;

    /** The fonts added from files, by path */
    TMap<FString, FUIFont> FileFonts;

    /** The shortcuts whose commands something held back, with the frame that last held each */
    TMap<FString, int32> HeldShortcuts;

    /** The frame that last held back every shortcut; unset when none has */
    TOptional<int32> ShortcutsHeldFrame;

    /** The application's settings, where the UI keeps its own; they outlive the context */
    class MSettings* Settings = nullptr;

    /** ui.Density: compact or comfortable rows */
    TSetting<FString> DensitySetting;

    /** ui.Scale: the user's UI scale, on top of the display scale */
    TSetting<float> ScaleSetting;

    /** Seconds that a notification stays on screen */
    static constexpr float NotificationSeconds = 4.0f;

    /** Seconds that an error notification stays on screen */
    static constexpr float ErrorNotificationSeconds = 8.0f;

    /** Seconds that a notification with a button stays on screen */
    static constexpr float ActionNotificationSeconds = 12.0f;

    /** The widest a notification's text gets before it wraps, in design pixels */
    static constexpr float NotificationWrapWidth = 320.0f;

    /** The most notifications on screen at once */
    static constexpr int32 MaxNotifications = 4;

    /** Seconds to wait after a change before the layout file is written */
    static constexpr float SaveDelaySeconds = 1.0f;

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

    /** The panels that the UI draws, which the registries own */
    MUIPanelRegistry& Panels;

    /** The widgets drawn, while the UI inspector looks */
    MUIWidgetRecorder Recorder;

    /** True while the panels are shown */
    bool bPanelsVisible = true;

    /** True while nothing may hide the panels */
    bool bPanelsKeptShown = false;

    /** The layout to build in the next frame that draws panels */
    TOptional<FUILayout> PendingLayout;

    /** The layout in use: its name, whether the user changed it, and its shape as last read or saved, which is saved again while the dock tree does not exist */
    FUILayout CurrentLayout;

    /** The shape of the layout right after it was built, to tell when the user changes it */
    FString LayoutBaseline;

    /** True once the dock tree has been built in this session */
    bool bDockTreeBuilt = false;

    /** The layout that the panels start with, and that ResetLayout brings back */
    FString DefaultLayoutName = "Default";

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

    /** The dock nodes of the current layout */
    FUIDockTree Docks;

    /** Floating panels that the current layout names but no panel has, kept for saving */
    TArray<FUILayoutFloating> UnknownFloating;

    /** Ids of the panels that the layout has placed */
    TSet<FName> PlacedPanels;

    /** The panels that appear behind a tab and whose own tab is not made yet, with the ImGui tab that stays in front */
    TMap<FName, uint32> PanelsBehind;

    /** Ids of the panels to bring to the front in the next frame */
    TSet<FName> PanelsToFocus;

    /** Panels to move in the next frame, and where to */
    TMap<FName, EUIDock> PendingMoves;

    /** Floating panels to place in the next frame, by panel id */
    TMap<FName, FUILayoutFloating> PendingFloating;

    /** True while the Save Layout as dialog is open */
    bool bSaveLayoutDialogOpen = false;

    /** True when the dialog must open in the next frame */
    bool bSaveLayoutDialogRequested = false;

    /** The name typed into the Save Layout as dialog */
    FString SaveLayoutName;

    /** Why the last Save of the dialog failed, shown under the name, or empty */
    FString SaveLayoutError;
};
