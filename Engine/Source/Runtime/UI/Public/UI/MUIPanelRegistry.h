#pragma once

#include "CoreMinimal.h"
#include "UI/EUIIcon.h"

// Where a panel sits in the default layout
enum class EUIDock : uint8
{
    Left,
    Right,       // The whole right side
    RightTop,    // The upper part of the right side, such as an outliner
    RightBottom, // The lower part of the right side, such as details
    Bottom,
    Center,
    Floating, // Not docked: a window the user can place
};

// A panel that an application, a game or a plugin adds to the UI. The UI draws it in a
// window that the user can dock, move and close
struct FUIPanelDesc final
{
    /** Unique id, such as "MoonMiner.Run". Saved layouts refer to it, so keep it stable */
    FString Id;

    /** The ids the panel had before a rename: layouts and states saved with one of them still place and open the panel */
    TArray<FString> OldIds{};

    /** The title on the panel's tab */
    FString Title;

    /** The group the panel is listed under in the Window menu, such as "Debug", "Scene" or "Assets" */
    FString Group = "General";

    /** The icon in menus */
    EUIIcon Icon = EUIIcon::None;

    /** Where the panel goes in the default layout */
    EUIDock DefaultDock = EUIDock::Right;

    /** True when the panel is open the first time a user sees it */
    bool bOpenByDefault = false;

    /** False for a panel that must stay open, such as the scene viewport of an editor */
    bool bCanClose = true;

    /** True for a panel that leaves the keyboard to the program while it has focus, such as a viewport that plays a game */
    bool bPassesKeys = false;

    /** True for a panel whose content reaches its left and right edges, such as a list whose rows span the panel; the panel indents its other content with SUI::GetPanelMargin */
    bool bEdgeToEdge = false;

    /** Draws the content, each frame while the panel is open. It must not register or unregister panels */
    TFunction<void()> Draw{};

    /** A number that the panel's tab shows after its title, such as new or waiting items; 0 or null shows none */
    TFunction<int32()> GetCount{};

    /** True when Name is the panel's id, or one it had before */
    [[nodiscard]] bool HasId(FStringView Name) const { return Id == Name || OldIds.Contains(FString(Name)); }
};

// Which panels are open, as saved between runs
struct FUIPanelState final
{
    /** Ids of open panels, sorted */
    TArray<FString> Open;

    /** Ids of closed panels, sorted */
    TArray<FString> Closed;
};

// A registered panel and whether it is open
struct FUIPanel final
{
    /** What the panel is */
    FUIPanelDesc Desc;

    /** True while the panel is open */
    bool bOpen = false;
};

// The panels of one application, and which of them are open. It remembers the open state
// of panels between runs, also for panels that register after the state was loaded
//
//     Application.GetUI().GetPanels().Register({.Id = "MyGame.Stats", .Title = "Stats", .Draw = [this]() { DrawStats(); }});
//     Application.GetUI().GetPanels().Unregister("MyGame.Stats");   // in OnShutdown
class MUIPanelRegistry final
{
public: // Functions
    /** Adds a panel. Checks that its id is new */
    void Register(FUIPanelDesc Desc);

    /** Removes the panel Id. Does nothing when there is none */
    void Unregister(FStringView Id);

    /** Opens or closes the panel Id */
    void SetOpen(FStringView Id, bool bOpen);

    /** True when the panel Id is registered and open */
    [[nodiscard]] bool IsOpen(FStringView Id) const;

    /** The description of the registered panel Id, or null */
    [[nodiscard]] const FUIPanelDesc* FindDesc(FStringView Id) const;

    /** True when at least one panel is open */
    [[nodiscard]] bool HasOpenPanels() const;

    /** The panels, in the order they were registered */
    [[nodiscard]] const TArray<FUIPanel>& GetPanels() const { return Panels; }

    /** A number that changes whenever a panel is registered, removed, opened or closed */
    [[nodiscard]] uint64 GetRevision() const { return Revision; }

    /** The open state of every panel known, for saving */
    [[nodiscard]] FUIPanelState SaveState() const;

    /** Restores a saved state. Applies to the panels registered now and to those that register later; ids of unknown panels are kept */
    void LoadState(const FUIPanelState& State);

    /** Forgets the saved state: every panel goes back to being open or closed as its description wants */
    void ResetState();

    /** True when a saved state was loaded or a panel was opened or closed, so the panels are no longer as their defaults left them */
    [[nodiscard]] bool HasSavedState() const { return !SavedOpen.IsEmpty() || !SavedClosed.IsEmpty(); }

private: // Variables
    /** The panels, in the order they were registered */
    TArray<FUIPanel> Panels;

    /** Ids saved as open */
    TSet<FString> SavedOpen;

    /** Ids saved as closed */
    TSet<FString> SavedClosed;

    /** Changes whenever the panels or their open state change */
    uint64 Revision = 0;
};
