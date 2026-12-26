#pragma once

#include "Application/CommandBar/Types/FCommandBarData.h"
#include "Application/CommandBar/Types/FCommandBarLines.h"
#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"

// The one command bar: a search that finds and runs commands, settings and what sources add
class WCommandBarWidget final
{
public: // Functions
    /** The bar of InApplication, opened and closed by InToggleKey when it has one */
    WCommandBarWidget(class MApplication& InApplication, TOptional<EKey> InToggleKey);

    /** Adds Source's rows, before the bar's own; it must outlive the bar or be removed */
    void AddSource(class MCommandBarSource& Source);

    /** Removes Source's rows */
    void RemoveSource(class MCommandBarSource& Source);

    /** Adds Commands' commands, or none when null; WhyNot says why one cannot run now */
    void SetCommands(class MCommandRegistry* Commands, TFunction<FString(const struct FCommandDesc&)> WhyNot = {});

    /** Adds a row for each setting; off where a source shows settings its own way */
    void SetSettingRows(bool bShown) { Lines.SetSettingRows(bShown); }

    /** True when its owner draws it with DrawField, as a top bar does; else it drops from the window's top */
    void SetInPlace(bool bInPlace) { bDrawnInPlace = bInPlace; }

    /** False where the key must not open the bar, as in the editor, which is reached with the mouse */
    void SetKeyUsed(bool bUsed) { bKeyUsed = bUsed; }

    /** Opens the bar with the search Query */
    void Open(FStringView Query = {});

    /** True while the bar takes typing */
    [[nodiscard]] bool IsOpen() const { return Data.bOpen; }

    /** Opens and closes it on its key, and draws it when no owner does; once per frame */
    void Update();

    /** Draws the bar Width wide where the layout is; its rows drop below it */
    void DrawField(float Width);

private:
    /** Draws the open bar with its pivot At a point, or at the window's top */
    void DrawOpen(TOptional<FVector2> At);

    /** Draws the search with its scope; what the keys did in it */
    [[nodiscard]] EUIFieldEvent DrawSearch();

    /** Draws the rows in a list that is as tall as they are, up to a limit; true when one was clicked */
    [[nodiscard]] bool DrawItems();

    /** Draws one row; true when it was clicked */
    [[nodiscard]] bool DrawItem(const FCommandBarItem& Item, int32 Index);

    /** Draws the name with its matching letters lit, from X up to Right; where it ends */
    static float DrawName(const class WUICanvasWidget& Canvas, const FCommandBarItem& Item, float X, float Right, float Top);

    /** Draws what the last run said at Position, while it shows */
    void DrawMessage(FVector2 Position, float Width);

    /** The sources, the bar's own rows last */
    [[nodiscard]] TArrayView<class MCommandBarSource* const> GetSources() const { return Sources; }

    /** The name of the toggle key, such as "`" */
    [[nodiscard]] FStringView GetKeyName() const;

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The key that opens and closes it */
    TOptional<EKey> ToggleKey;

    /** False while the key does not open the bar */
    bool bKeyUsed = true;

    /** The bar's state, which only the LCommandBarLibrary library writes */
    FCommandBarData Data;

    /** The bar's own rows */
    FCommandBarLines Lines;

    /** Where rows come from, Lines last */
    TArray<class MCommandBarSource*> Sources;

    /** True when its owner draws it */
    bool bDrawnInPlace = false;

    /** True when the dialog must open in the next draw */
    bool bOpenDialog = false;

    /** True while the dialog shows */
    bool bDialogShown = false;

    /** The width of the open bar, in points */
    static constexpr float OpenWidth = 600.0f;

    /** The height of a row, in points */
    static constexpr float RowHeight = 24.0f;

    /** The most the list grows to, in points */
    static constexpr float MaxListHeight = 320.0f;
};
