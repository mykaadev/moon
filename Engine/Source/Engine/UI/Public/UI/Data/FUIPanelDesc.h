#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/Data/FUISite.h"
#include "UI/UITypes.h"

// A panel that the user can open, close and dock: what it is called, where it goes and what draws it
//
//     FUIPanelDesc Run("Playground.Run", "Run");
//     Run.DefaultDock = EUIDock::Left;
//     Run.Draw = [this] { DrawRun(); };
//     Panels.Register(MoveTemp(Run));
struct FUIPanelDesc final
{
    /** A panel with its id and the title on its tab; InSite stays left out, so it is the line that makes the description */
    FUIPanelDesc(FName InId, FStringView InTitle, FUISite InSite = FUISite::Here())
        : Id(InId)
        , Title(InTitle)
        , Site(InSite)
    {
    }

    /** Unique id, such as "Playground.Run". Saved layouts refer to it, so keep it stable; the registry keeps its own copy of the text */
    FName Id;

    /** The ids the panel had before a rename: layouts and states saved with one of them still place and open the panel */
    TArray<FName> OldIds;

    /** The title on the panel's tab */
    FString Title;

    /** The group the panel is listed under in the Window menu, one of FUIPanelGroups */
    FName Group = FUIPanelGroups::General;

    /** True for a panel an editor lists in the top section of its Window menu; every other listed panel goes under Debug */
    bool bMainSection = false;

    /** Where the panel goes in the Window menu: lower numbers come first, equal numbers keep the order they registered */
    int32 MenuOrder = 100;

    /** False for a panel the Window menu leaves out, such as one another panel opens */
    bool bListed = true;

    /** The console command that opens and closes the panel, whose shortcut the Window menu shows; empty for none */
    FString ToggleCommand;

    /** The icon in menus */
    EUIIcon Icon = EUIIcon::None;

    /** Where the panel goes in the default layout */
    EUIDock DefaultDock = EUIDock::Right;

    /** The size, in design pixels, of the panel the first time it floats */
    FVector2 DefaultSize = FVector2(320.0f, 240.0f);

    /** True when the panel is open the first time a user sees it */
    bool bOpenByDefault = false;

    /** False for a panel that must stay open, such as the scene viewport of an editor */
    bool bCanClose = true;

    /** True for a panel that leaves the keyboard to the program while it has focus, such as a viewport that plays a game */
    bool bPassesKeys = false;

    /** True for a panel whose content reaches its left and right edges, such as a list whose rows span the panel; the panel indents its other content with SUI::GetPanelMargin */
    bool bEdgeToEdge = false;

    /** Builds what the panel needs before its first Draw, once per registration; the owner undoes it when it unregisters the panel */
    TFunction<void()> Create{};

    /** Draws the content, each frame while the panel is open. It may register more panels */
    TFunction<void()> Draw{};

    /** A number that the panel's tab shows after its title, such as new or waiting items; 0 or null shows none */
    TFunction<int32()> GetCount{};

    /** Adds items at the end of the menu the panel's tab opens with a right click */
    TFunction<void()> TabMenu{};

    /** The line of code that made the description, which the UI inspector opens for the panel's window */
    FUISite Site;

    /** True when Name is the panel's id, or one it had before */
    [[nodiscard]] bool HasId(FName Name) const { return Id == Name || OldIds.Contains(Name); }
};

// Which panels are open, as saved between runs
