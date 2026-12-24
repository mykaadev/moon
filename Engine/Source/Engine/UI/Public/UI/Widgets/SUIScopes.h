#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// Draws all text in Font while it exists
class SUIFontScope final
{
public: // Functions
    /** Constructor */
    explicit SUIFontScope(EUIFont Font);

    /** The same, with text Scale times as large, as on a canvas that zooms */
    SUIFontScope(EUIFont Font, float Scale);

    /** Returns to the previous font */
    ~SUIFontScope();

    SUIFontScope(const SUIFontScope&) = delete;
    SUIFontScope& operator=(const SUIFontScope&) = delete;
};

// Disables every widget drawn while it exists, when bDisabled is true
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

// Shows every checkbox drawn while it exists half full, neither on nor off, when bMixed is true
class SUIMixedScope final
{
public: // Functions
    /** Constructor */
    explicit SUIMixedScope(bool bMixed);

    /** Shows them on or off again */
    ~SUIMixedScope();

    SUIMixedScope(const SUIMixedScope&) = delete;
    SUIMixedScope& operator=(const SUIMixedScope&) = delete;
};

// Keeps widgets made while it lives apart from same-labeled widgets elsewhere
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
