#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIDockTree.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/FUILayout.h"
#include "UI/Types/FUIMenuSearch.h"
#include "UI/Types/FUINotifyAction.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Types/FUIWindowState.h"
#include "UI/Types/UITypes.h"

// The UI layer of one application, over the ImGui context it owns
class MUIContext final
{
public: // Variables
    /** The settings section of the UI's looks: scale and colors */
    static constexpr FStringView SettingsSection = "Appearance";

public: // Functions
    /** Creates the ImGui context, loads fonts, registers ui.Scale in Settings */
    [[nodiscard]] static TResult<TUniquePtr<MUIContext>> Create(class MSettingRegistry& Settings, MUIPanelRegistry& Panels,
        class MWindow& Window);

    /** Saves the layout and the colors, and destroys the ImGui context */
    ~MUIContext();

    MUIContext(const MUIContext&) = delete;
    MUIContext& operator=(const MUIContext&) = delete;

    /** Changes the look for this run only, such as in a test */
    void SetStyle(const FUIStyle& InStyle);

    /** Uses the user's scale Scale from now on, and keeps it as the user's choice */
    void SetScale(float Scale);

    /** The colors this user picked; every program that draws a UI shares them */
    [[nodiscard]] const FUIColors& GetUserColors() const { return UserColors; }

    /** Uses Colors from now on, and keeps them for this user in every program a moment later */
    void SetUserColors(const FUIColors& Colors);

    /** Puts every color back to its default and forgets the user's colors */
    void ResetUserColors();

    /** The icons that tools draw */
    [[nodiscard]] class MUIIcons& GetIcons() const { return *Icons; }

    /** Reads the icons again whose files changed; the window does it each time it comes back to the front */
    void ReloadIcons();

    /** The look in use */
    [[nodiscard]] const FUIStyle& GetStyle() const { return Style; }

    /** Pixels for each design pixel: the display scale times the user's scale */
    [[nodiscard]] float GetScale() const { return DisplayScale * Style.Scale; }

    /** How much larger than usual widgets are now, as on a canvas that zooms */
    [[nodiscard]] float GetZoom() const { return Zooms.IsEmpty() ? 1.0f : Zooms.Last(); }

    /** Draws widgets Zoom times as large as usual until PopZoom. LUILibrary::PushZoom also makes the text and the spaces so */
    void PushZoom(float Zoom) { Zooms.Add(Zoom); }

    /** Goes back to the zoom before */
    void PopZoom() { Zooms.RemoveAt(Zooms.Num() - 1); }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] MUIPanelRegistry& GetPanels() { return Panels; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] const MUIPanelRegistry& GetPanels() const { return Panels; }

    /** The recorder of the widgets drawn, which the UI inspector starts while it is open */
    [[nodiscard]] MUIWidgetRecorder& GetRecorder() { return Recorder; }

    /** The context of the current ImGui context, or null in a program that draws no UI */
    [[nodiscard]] static MUIContext* FindCurrent();

    /** Shows or hides all panels at once; hiding does nothing while panels are kept shown */
    void SetPanelsVisible(bool bVisible);

    /** Keeps panels shown whatever asks to hide them */
    void KeepPanelsShown(bool bKeep);

    /** True while the panels are shown */
    [[nodiscard]] bool ArePanelsVisible() const { return bPanelsVisible; }

    /** Opens panel Id and brings it to the front of its dock next frame */
    void FocusPanel(FName Id);

    /** True while the panel Id is open and can be seen */
    [[nodiscard]] bool IsPanelShown(FName Id) const;

    /** True when the panel Id is open and shown: its tab is the front one, or it floats */
    [[nodiscard]] bool IsPanelInFront(FName Id) const;

    /** The panels in the documents' area, the middle of the main window, in their order */
    [[nodiscard]] TArray<FName> GetDocumentPanels() const;

    /** The panel that has the keyboard; none for another window, such as a menu */
    [[nodiscard]] FName FindFocusedPanel() const;

    /** The panel in front of the documents' area; none when it is empty */
    [[nodiscard]] FName GetFrontDocumentPanel() const;

    /** The panel in front of the dock that holds the panel Id */
    [[nodiscard]] FName FindPanelInFrontOf(FName Id) const;

    /** The corner and size of the panel Id as last drawn, in pixels of the frame */
    [[nodiscard]] bool FindPanelArea(FName Id, FVector2& OutPosition, FVector2& OutSize) const;

    /** Moves the panel Id to Dock in the next frame; EUIDock::Floating takes it out of its dock */
    void MovePanel(FName Id, EUIDock Dock);

    /** Switches to the preset or saved layout Name, in the next frame */
    void ApplyLayout(FStringView Name);

    /** Switches back to the default layout, in the next frame */
    void ResetLayout();

    /** Sets the layout that the panels start with when the user has none */
    void SetDefaultLayout(FStringView Name) { DefaultLayoutName = FString(Name); }

    /** Applies CommandLine's panel options */
    void ApplyCommandLine(const class FCommandLine& CommandLine);

    /** The layout that the panels start with, and that ResetLayout brings back */
    [[nodiscard]] const FString& GetDefaultLayout() const { return DefaultLayoutName; }

    /** Saves the current layout under Name, for the user, and switches to it */
    TResult<void> SaveLayoutAs(FStringView Name);

    /** The name of the layout in use */
    [[nodiscard]] const FString& GetLayoutName() const { return CurrentLayout.Name; }

    /** The engine's preset layouts, then the user's saved layouts */
    [[nodiscard]] TArray<FString> GetLayoutNames() const;

    /** Asks for a name and saves the current layout under it; the dialog shows in the next frame */
    void OpenSaveLayoutDialog();

    /** Reads the layout from Path if it exists and writes it on change */
    TResult<void> SetSettingsFile(FStringView Path);

    /** Shows a short corner message for a few seconds */
    void Notify(EUINotify Type, FStringView Text, FUINotifyAction Action = FUINotifyAction());

    /** Starts the UI's frame, DeltaTime seconds after the last one, before anything builds its windows */
    void BeginFrame(float DeltaTime);

    /** The seconds that all frames took together, by the clock of the program */
    [[nodiscard]] double GetTime() const;

    /** Draws panels, dialogs and notifications on top and ends the frame */
    [[nodiscard]] struct ImDrawData* EndFrame();

    /** Where panel Id begins in window points, for an automated click */
    [[nodiscard]] TOptional<FVector2> FindPanelOrigin(FName Id) const;

    /** Lets the mouse's presses and wheel reach the listeners after the UI until the next frame begins */
    void PassMouse() { bPassesMouse = true; }

    /** Lets fingers in the box of Size at Position, in window points, reach the listeners after the UI; for the panel that is drawn now, in this frame */
    void ShareArea(FVector2 Position, FVector2 Size);

    /** True while the mouse belongs to the UI, such as over a panel */
    [[nodiscard]] bool KeepsMouse() const;

    /** True when what goes down at Position, in window points, belongs to the UI. It needs no mouse there, so it also answers for a finger */
    [[nodiscard]] bool KeepsPlace(FVector2 Position) const;

    /** A finger is down at Position, in window points: the UI takes it as the left mouse button */
    void HoldFinger(FVector2 Position);

    /** The finger is gone */
    void ReleaseFinger();

    /** Moves the UI's mouse to Position, in window points, as an automated run's click does */
    void AddMousePosition(FVector2 Position);

    /** Presses or lets go of the UI's left or right mouse button, as an automated run's click does */
    void AddMouseButton(bool bRight, bool bDown);

    /** The TrueType font named Key, added to the atlas from what Read gives on first use */
    [[nodiscard]] FUIFont FindOrAddFont(FStringView Key, const TFunction<TResult<TArray<uint8>>()>& Read);

    /** One of the tools' fonts, for drawing with a canvas */
    [[nodiscard]] FUIFont GetToolFont(EUIFont Font) const { return FUIFont(GetFont(Font)); }

private: // Functions
    // The widgets read the fonts, the style and the panels
    friend class LUILibrary;

    // The search of the open menu keeps its words here
    friend class WUIMenuSearchWidget;

    // The dialog and the notifications read and change the layout and notification state
    friend class LUIOverlaysLibrary;

    // The buttons of floating windows keep their sizes here
    friend class WUIWindowBarWidget;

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
    MUIContext(class MSettingRegistry& InSettings, MUIPanelRegistry& InPanels, float InDisplayScale);

    /** Hands a platform event to the UI */
    void OnWindowEvent(const union SDL_Event& Event);

    /** The place of a mouse press in the input list that leaves the field typed in; or IndexNone */
    [[nodiscard]] static int32 FindLeavingPress();

    /** Draws panels, dialogs and notifications on top and saves the layout and the colors when they changed */
    void DrawOverlays();

    /** Writes the layout and the colors a moment after a change, not on every frame of a drag */
    void SaveSettingsWhenSettled();

    /** Counts down the notifications' time on screen and removes those whose time is up */
    void ExpireNotifications();

    /** Registers ui.Scale; a change from any layer changes the look */
    void RegisterSettings();

    /** The style that the settings ask for */
    [[nodiscard]] FUIStyle MakeSettingsStyle() const;

    /** Reads the user's colors from their file, when this run has a user settings file */
    void LoadUserColors();

    /** Writes the user's colors to their file, or removes it when none differ from the defaults */
    void SaveUserColors();

    /** The file of the user's colors, beside the user's settings; empty for runs without one */
    [[nodiscard]] FString GetUserColorsFile() const;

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

    /** True when the panel Desc sits in the documents' area, or goes there when it first shows */
    [[nodiscard]] bool IsInMiddle(const FUIPanelDesc& Desc) const;

    /** True when the panel Desc is not drawn: behind the documents' front one, or about a scene that another document hides */
    [[nodiscard]] bool IsSteppedAside(const FUIPanelDesc& Desc) const;

    /** Lists the panels of the documents' area and picks its front one when it has none */
    void UpdateMiddle();

    /** Draws the open panel Panel in its window */
    void DrawPanel(const FUIPanel& Panel);

    /** Draws the window buttons of each floating dock, and closes its panels when asked */
    void DrawDockButtons();

    /** Places the next window where the layout floats the panel Desc, once */
    void PlaceFloatingPanel(const FUIPanelDesc& Desc);

    /** Docks the panels that the layout does not place and runs the asked moves */
    void PlacePanels(uint32 DockSpaceId);

    /** Docks each unplaced panel where the layout keeps its id, else at its default dock */
    void PlaceNewPanels(uint32 DockSpaceId);

    /** Notes the tab shown where panel Desc is about to appear unasked */
    void NoteFrontTab(const FUIPanelDesc& Desc);

    /** Shows the noted tab again, which the panel Desc took the front from when its own tab was made */
    void StayBehind(const FUIPanelDesc& Desc);

    /** The live dock node where the layout keeps the id of the panel Desc, or 0 */
    [[nodiscard]] uint32 TakeKeptNode(const FUIPanelDesc& Desc);

    /** Where panel Desc floats when moved out of its dock, in design pixels */
    [[nodiscard]] FVector2 GetFloatPosition(const FUIPanelDesc& Desc, FVector2 Size) const;

    /** Marks the layout as modified when the user changed what it shows */
    void UpdateLayoutModified();

    /** Draws the menu of a panel's tab: close, move, float */
    void DrawTabMenu(const FUIPanel& Panel);

    /** Closes the open panels that can close in the dock node DockId, except the panel Id */
    void CloseOtherTabs(FName Id, uint32 DockId);

    /** Saves the layout under the typed name; false on failure, with the reason kept */
    [[nodiscard]] bool SaveTypedLayout();

    /** Builds the dock tree of Layout, and opens and places its panels */
    void BuildLayout(const FUILayout& Layout, uint32 DockSpaceId);

    /** The layout as the user sees it now, from the dock tree */
    [[nodiscard]] FUILayout CaptureLayout() const;

    /** The dock position that the panel is in now, or Floating when it floats */
    [[nodiscard]] TOptional<EUIDock> GetPanelDock(const FUIPanelDesc& Desc) const;

    /** The folder of the user's saved layouts, or empty when layouts are not kept */
    [[nodiscard]] FString GetSavedLayoutDirectory() const;

    /** Writes the colors when they changed, and the layout file when there is one */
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

    /** How much larger than usual widgets are, the zoom in use last */
    TArray<float> Zooms;

    /** True when something drawn in this frame passes the mouse on */
    bool bPassesMouse = false;

    /** The window that shares an area, by its id; 0 for none, and when a frame begins */
    uint32 SharedWindow = 0;

    /** The corner of the shared area, in window points */
    FVector2 SharedPosition;

    /** The size of the shared area, in points */
    FVector2 SharedSize;

    /** The corner and the size of the panel that shows the game, and frames since it did; more than one while it is hidden */
    FVector2 GamePosition;
    FVector2 GameSize;
    int32 FramesSinceGame = 0;

    /** True once some panel showed the game: it fills the window in a program without one */
    bool bGameInPanel = false;

    /** The fonts added from files, by path */
    TMap<FString, FUIFont> FileFonts;

    /** The shortcuts whose commands something held back, with the frame that last held each */
    TMap<FString, int32> HeldShortcuts;

    /** The frame that last held back every shortcut; unset when none has */
    TOptional<int32> ShortcutsHeldFrame;

    /** True in a frame whose mouse press waits for the field it leaves */
    bool bPressWaits = false;

    /** The application's settings, where the UI keeps its own; they outlive the context */
    class MSettingRegistry* Settings = nullptr;

    /** ui.Scale: the user's UI scale, on top of the display scale */
    TSetting<float> ScaleSetting;

    /** The colors the user picked, put into every style the settings make */
    FUIColors UserColors;

    /** True when the colors changed since their file was written */
    bool bColorsDirty = false;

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

    /** Seconds to wait after a change before the layout and the colors are written */
    static constexpr float SaveDelaySeconds = 1.0f;

    /** The look in use */
    FUIStyle Style;

    /** The icons that tools draw */
    TUniquePtr<class MUIIcons> Icons;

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

    /** The search of the open menu */
    FUIMenuSearch MenuSearch;

    /** The widgets drawn, while the UI inspector looks */
    MUIWidgetRecorder Recorder;

    /** True while the panels are shown */
    bool bPanelsVisible = true;

    /** True while nothing may hide the panels */
    bool bPanelsKeptShown = false;

    /** The layout to build in the next frame that draws panels */
    TOptional<FUILayout> PendingLayout;

    /** The layout in use: name, whether the user changed it, and its last read or saved shape */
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

    /** True when the layout file or the colors file is out of date */
    bool bSettingsDirty = false;

    /** Seconds since the layout file went out of date, or since the last change of a color */
    float SecondsDirty = 0.0f;

    /** The panel revision that the layout file has */
    uint64 SavedPanelRevision = 0;

    /** The dock nodes of the current layout */
    FUIDockTree Docks;

    /** Floating panels that the current layout names but no panel has, kept for saving */
    TArray<FUILayoutFloating> UnknownFloating;

    /** Ids of the panels that the layout has placed */
    TSet<FName> PlacedPanels;

    /** The panels behind a tab whose own tab is not made yet */
    TMap<FName, uint32> PanelsBehind;

    /** Ids of the panels to bring to the front in the next frame */
    TSet<FName> PanelsToFocus;

    /** The panel in front of the documents' area: the only one of them drawn */
    FName MiddleFront;

    /** The panels of the documents' area, in the order they came */
    TArray<FName> MiddleOrder;

    /** Panels to move in the next frame, and where to */
    TMap<FName, EUIDock> PendingMoves;

    /** Floating panels to place in the next frame, by panel id */
    TMap<FName, FUILayoutFloating> PendingFloating;

    /** The floating windows, docks and dialogs that are minimized or maximized, by ImGui id */
    TMap<uint32, FUIWindowState> WindowStates;

    /** True in the frame the close button of the dialog being drawn is pressed */
    bool bDialogClosed = false;

    /** True while the Save Layout as dialog is open */
    bool bSaveLayoutDialogOpen = false;

    /** True when the dialog must open in the next frame */
    bool bSaveLayoutDialogRequested = false;

    /** The name typed into the Save Layout as dialog */
    FString SaveLayoutName;

    /** Why the last Save of the dialog failed, shown under the name, or empty */
    FString SaveLayoutError;
};
