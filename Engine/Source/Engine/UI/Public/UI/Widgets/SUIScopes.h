#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUISite.h"
#include "UI/UITypes.h"

// Draws all text in Font while it exists
//
//     {
//         SUIFontScope Mono(EUIFont::Mono);
//         SUI::Text(AssetId.ToString());
//     }
class SUIFontScope final
{
public: // Functions
    /** Constructor */
    explicit SUIFontScope(EUIFont Font);

    /** Returns to the previous font */
    ~SUIFontScope();

    SUIFontScope(const SUIFontScope&) = delete;
    SUIFontScope& operator=(const SUIFontScope&) = delete;
};

// Turns off every widget drawn while it exists, when bDisabled is true
//
//     {
//         SUIDisabledScope Disabled(IsBuilding());
//         if (SUI::Button("Build")) { Build(); }
//     }
class SUIDisabledScope final
{
public: // Functions
    /** Constructor */
    explicit SUIDisabledScope(bool bDisabled);

    /** Turns the widgets back on */
    ~SUIDisabledScope();

    SUIDisabledScope(const SUIDisabledScope&) = delete;
    SUIDisabledScope& operator=(const SUIDisabledScope&) = delete;
};

// Keeps the widgets made while it lives apart from widgets with the same labels elsewhere,
// such as the buttons of each row of a list
//
//     for (const FItem& Item : Items)
//     {
//         const SUIIdScope Scope(Item.Name);
//         if (SUI::IconButton(EUIIcon::Trash, "Delete")) { ... }
//     }
class SUIIdScope final
{
public: // Functions
    /** Starts the scope named Id */
    explicit SUIIdScope(FStringView Id);

    /** Ends it */
    ~SUIIdScope();

    SUIIdScope(const SUIIdScope&) = delete;
    SUIIdScope& operator=(const SUIIdScope&) = delete;
};

// Records the widget drawn last for the UI inspector when the scope ends, while the inspector
// is open. A widget opens one first, so its record comes after it drew, even on a return
//
//     bool SUI::Checkbox(FStringView Label, bool& bValue, FUISite Site)
//     {
//         const SUIRecordScope Record("Checkbox", Label, "Field, Text, Accent", Site);
//         return ImGui::Checkbox(...);
//     }
class SUIRecordScope final
{
public: // Functions
    /** Starts the scope of a widget of Kind named Id, which reads the style tokens Tokens and was drawn at Site. Kind and Tokens are text literals */
    SUIRecordScope(FStringView InKind, FStringView InId, FStringView InTokens, FUISite InSite)
        : Kind(InKind), Id(InId), Tokens(InTokens), Site(InSite)
    {
    }

    /** Records the widget drawn last */
    ~SUIRecordScope();

    SUIRecordScope(const SUIRecordScope&) = delete;
    SUIRecordScope& operator=(const SUIRecordScope&) = delete;

private: // Variables
    /** The kind of widget */
    FStringView Kind;

    /** The identity of the widget in its panel */
    FStringView Id;

    /** The style tokens the widget reads */
    FStringView Tokens;

    /** The line of code that drew the widget */
    FUISite Site;
};
