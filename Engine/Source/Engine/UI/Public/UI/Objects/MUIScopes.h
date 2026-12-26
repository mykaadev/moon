#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// Draws all text in Font while it exists
class MUIFontScope final
{
public: // Functions
    /** Constructor */
    explicit MUIFontScope(EUIFont Font);

    /** The same, with text Scale times as large, as on a canvas that zooms */
    MUIFontScope(EUIFont Font, float Scale);

    /** Returns to the previous font */
    ~MUIFontScope();

    MUIFontScope(const MUIFontScope&) = delete;
    MUIFontScope& operator=(const MUIFontScope&) = delete;
};

// Disables every widget drawn while it exists, when bDisabled is true
class MUIDisabledScope final
{
public: // Functions
    /** Constructor */
    explicit MUIDisabledScope(bool bDisabled);

    /** Turns the widgets back on */
    ~MUIDisabledScope();

    MUIDisabledScope(const MUIDisabledScope&) = delete;
    MUIDisabledScope& operator=(const MUIDisabledScope&) = delete;
};

// Shows every checkbox drawn while it exists half full, neither on nor off, when bMixed is true
class MUIMixedScope final
{
public: // Functions
    /** Constructor */
    explicit MUIMixedScope(bool bMixed);

    /** Shows them on or off again */
    ~MUIMixedScope();

    MUIMixedScope(const MUIMixedScope&) = delete;
    MUIMixedScope& operator=(const MUIMixedScope&) = delete;
};

// Keeps widgets made while it lives apart from same-labeled widgets elsewhere
class MUIIdScope final
{
public: // Functions
    /** Starts the scope named Id */
    explicit MUIIdScope(FStringView Id);

    /** Ends it */
    ~MUIIdScope();

    MUIIdScope(const MUIIdScope&) = delete;
    MUIIdScope& operator=(const MUIIdScope&) = delete;
};

// Draws the widgets made while it lives at a place on the screen, larger or smaller than usual, such as over a canvas that
// zooms. What comes after it lies where it would without it
class MUIPlacedScope final
{
public: // Functions
    /** Starts at Place on the screen, with everything Zoom times as large as usual */
    MUIPlacedScope(FVector2 Place, float Zoom);

    /** Goes back to where the widgets were */
    ~MUIPlacedScope();

    MUIPlacedScope(const MUIPlacedScope&) = delete;
    MUIPlacedScope& operator=(const MUIPlacedScope&) = delete;

private: // Variables
    /** Where the next widget goes, where the last line ended, and how far the widgets reach */
    FVector2 Cursor;
    FVector2 CursorBefore;
    FVector2 CursorMost;

    /** The sizes of this line and the one before */
    FVector2 Line;
    FVector2 LineBefore;
};
