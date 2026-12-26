#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "UI/Types/FUIPanelGroups.h"
#include "UI/Types/FUISite.h"
#include "UI/Types/UITypes.h"

// A panel the user can open, close and dock: its name, place and drawing function
struct FUIPanelDesc final
{
    /** A panel with its id and tab title; InSite defaults to the calling line */
    FUIPanelDesc(FName InId, FStringView InTitle, FUISite InSite = FUISite::Here())
        : Id(InId)
        , Title(InTitle)
        , Site(InSite)
    {
    }

    /** Unique id, such as "Playground.Run"; saved layouts use it, so keep it stable */
    FName Id;

    /** Other ids that find the panel, such as those it had before a rename */
    TArray<FName> OldIds;

    /** The title on the panel's tab */
    FString Title;

    /** The group the panel is listed under in the Window menu over a game, one of FUIPanelGroups; the editor's menu uses bMainSection */
    FName Group = FUIPanelGroups::General;

    /** True for a panel an editor lists in the Window menu's top section */
    bool bMainSection = false;

    /** Window menu order: lower numbers first, ties keep registration order */
    int32 MenuOrder = 100;

    /** False for a panel the Window menu leaves out, such as one another panel opens */
    bool bListed = true;

    /** The console command that opens and closes the panel; empty for none */
    FString ToggleCommand;

    /** The icon in menus */
    FUIIcon Icon = EUIIcon::None;

    /** Where the panel docks when open by default, when bDocksWhenOpened, or on Reset to Default Place; others open floating */
    EUIDock DefaultDock = EUIDock::Right;

    /** The size, in design pixels, of the panel the first time it floats */
    FVector2 DefaultSize = FVector2(320.0f, 240.0f);

    /** True when the panel is open the first time a user sees it */
    bool bOpenByDefault = false;

    /** True for a panel that opens at DefaultDock the first time, not floating */
    bool bDocksWhenOpened = false;

    /** False for a panel that must stay open, such as the scene viewport of an editor */
    bool bCanClose = true;

    /** True for the tab of an open file: it has a close button, and layouts leave it out */
    bool bDocument = false;

    /** True for the panel that shows the open scene */
    bool bShowsScene = false;

    /** True for a panel about the scene, which hides while another document is in front */
    bool bSceneOnly = false;

    /** True for a panel that leaves the keyboard to the program while focused */
    bool bPassesKeys = false;

    /** True for a panel whose content spans left to right, such as a list */
    bool bEdgeToEdge = false;

    /** Builds what the panel needs before its first Draw, once per registration */
    TFunction<void()> Create{};

    /** Draws the content, each frame while the panel is open. It may register more panels */
    TFunction<void()> Draw{};

    /** A number the panel's tab shows after its title; 0 or null shows none */
    TFunction<int32()> GetCount{};

    /** What the mouse over the panel's tab in the editor's row of documents tells, such as what the number counts; null for the title */
    TFunction<FString()> GetTooltip{};

    /** Adds items at the end of the menu the panel's tab opens with a right click */
    TFunction<void()> TabMenu{};

    /** The line of code that made the description, which the UI inspector opens for the panel's window */
    FUISite Site;

    /** What its tab shows: the title, with what GetCount gives behind it */
    [[nodiscard]] FString GetTabTitle() const
    {
        const int32 Count = GetCount ? GetCount() : 0;
        return Count > 0 ? FString::Format("{}  {}", Title, Count) : Title;
    }

    /** True when Name is the panel's id, or one it had before */
    [[nodiscard]] bool HasId(FName Name) const { return Id == Name || OldIds.Contains(Name); }
};

// Which panels are open, as saved between runs
