#pragma once

#include "CoreMinimal.h"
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
//         if (SUI::IconButton(EUIIcon::Delete, "Delete")) { ... }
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
