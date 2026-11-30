#pragma once

#include "CoreMinimal.h"
#include "UI/UIPanels.h"
#include "UI/UIStyle.h"
#include "UI/UITypes.h"

// The UI layer of one application: its style, its fonts, its panels and its
// notifications. The application creates it right after the ImGui context and destroys
// it before; every FUI widget then draws with it
//
//     Application.GetUI().SetStyle(FUIStyle::Make(EUIDensity::Comfortable));
//     Application.GetUI().Notify(EUINotify::Success, "Project created.");
//     Application.GetUI().GetPanels().Register({.Id = "MyGame.Stats", .Title = "Stats", .Draw = ...});
//
// Owner of:   the style, the fonts in the ImGui font atlas, the panel registry, the dock layout, the open notifications
// Writes:     SetStyle, SetDisplayScale, GetPanels, SetPanelsVisible, ResetLayout, SetSettingsFile, Notify
// Reads:      GetStyle, GetScale, ArePanelsVisible
// Events:     none
// Uses:       Core, the ImGui context
// Saved:      the layout file: which panels are open
class MUIContext final
{
public: // Functions
    /** Loads the fonts into the current ImGui context and applies Style. Fails when no ImGui context exists */
    [[nodiscard]] static TResult<TUniquePtr<MUIContext>> Create(const FUIStyle& Style, float DisplayScale);

    /** Detaches from the ImGui context */
    ~MUIContext();

    MUIContext(const MUIContext&) = delete;
    MUIContext& operator=(const MUIContext&) = delete;

    /** Changes the look, for example the density or the user's scale */
    void SetStyle(const FUIStyle& InStyle);

    /** Changes the display scale, for example when the window moves to another monitor */
    void SetDisplayScale(float InDisplayScale);

    /** The look in use */
    [[nodiscard]] const FUIStyle& GetStyle() const { return Style; }

    /** Pixels for each design pixel: the display scale times the user's scale */
    [[nodiscard]] float GetScale() const { return DisplayScale * Style.Scale; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] FUIPanelRegistry& GetPanels() { return Panels; }

    /** The panels that the UI draws, docked or floating */
    [[nodiscard]] const FUIPanelRegistry& GetPanels() const { return Panels; }

    /** Shows or hides all panels at once, for example with a developer key */
    void SetPanelsVisible(bool bVisible);

    /** True while the panels are shown */
    [[nodiscard]] bool ArePanelsVisible() const { return bPanelsVisible; }

    /** Puts every panel back where its description wants it, in the next frame */
    void ResetLayout();

    /** Opens the panel Id and brings it to the front of its dock, in the next frame */
    void FocusPanel(FStringView Id);

    /** Reads which panels are open from Path when the file exists, and writes it there whenever it changes and when the context is destroyed */
    TResult<void> SetSettingsFile(FStringView Path);

    /** Shows a short message in the corner of the window for a few seconds */
    void Notify(EUINotify Kind, FStringView Text);

    /** Draws the panels and the notifications above everything else, and saves the layout when it changed. The application calls it once per frame, after its client */
    void DrawOverlays();

private:
    // The widgets read the fonts and the style
    friend class FUI;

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
    MUIContext(const FUIStyle& InStyle, float InDisplayScale);

    /** Writes the style into the ImGui style */
    void ApplyStyle();

    /** The context of the current ImGui context. Checks that one exists */
    [[nodiscard]] static MUIContext& Get();

    /** Draws the dock space and the open panels */
    void DrawPanels();

    /** Docks every panel where its description wants it */
    void BuildDefaultLayout(uint32 DockSpaceId);

    /** Writes the layout file, when there is one */
    void SaveSettings();

    /** The ImGui font of Font. The ImGui font atlas owns it */
    [[nodiscard]] struct ImFont* GetFont(EUIFont Font) const;

    /** The size to draw Font at, in pixels before scaling */
    [[nodiscard]] float GetFontSize(EUIFont Font) const;

private: // Variables
    /** Seconds that a notification stays on screen */
    static constexpr float NotificationSeconds = 4.0f;

    /** Seconds that an error notification stays on screen */
    static constexpr float ErrorNotificationSeconds = 8.0f;

    /** The most notifications on screen at once */
    static constexpr int32 MaxNotifications = 4;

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
    FUIPanelRegistry Panels;

    /** True while the panels are shown */
    bool bPanelsVisible = true;

    /** True when the default layout must be built in the next frame */
    bool bRebuildLayout = false;

    /** The layout file, or empty when the layout is not kept */
    FString SettingsPath;

    /** The panel revision that the layout file has */
    uint64 SavedPanelRevision = 0;

    /** The dock node of each dock position in the current layout, or 0 */
    TStaticArray<uint32, 7> DockNodes;

    /** Ids of the panels that the layout has placed */
    TSet<FString> PlacedPanels;

    /** Ids of the panels to bring to the front in the next frame */
    TSet<FString> PanelsToFocus;
};
