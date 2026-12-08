#pragma once

#include "CoreMinimal.h"
#include "SceneMenu/SceneMenuTypes.h"
#include "UI/UITypes.h"

// The test bench's scene menu, over the game's picture: the scenes under their features, the open
// one marked. The keys move its focus and pick the focused scene; the mouse picks a row
//
//     Menu.Draw(Painter, Scenes, Current);
//     if (const int32 Picked = Menu.TakePicked(); Picked != IndexNone) { Open(Picked); }
class SSandboxSceneMenu final
{
public: // Functions
    /** A closed menu drawn in the style and the fonts of UI */
    explicit SSandboxSceneMenu(const class MUIContext& InUI);

    /** Draws the menu of Scenes, Current the open one, while it is open; a click on a row picks it */
    void Draw(class SUIPainter& Painter, TArrayView<const FSandboxScene> Scenes, int32 Current);

    /** Opens the menu with the focus on Current, or closes it */
    void Toggle(int32 Current);

    /** True while the menu shows its list */
    [[nodiscard]] bool IsOpen() const { return bOpen; }

    /** Moves the focus Step rows on among Count scenes, such as -1 for the one above, and wraps around */
    void MoveFocus(int32 Step, int32 Count);

    /** Picks the focused scene */
    void PickFocused() { Picked = Focused; }

    /** The scene picked since the last call, which closes the menu; IndexNone for none */
    [[nodiscard]] int32 TakePicked();

private:
    /** Draws the list of Scenes, Current the open one */
    void DrawList(class SUIPainter& Painter, TArrayView<const FSandboxScene> Scenes, int32 Current);

private: // Variables
    /** The space between the menu and the picture's edges, in points */
    static constexpr float Margin = 16.0f;

    /** The menu's width, in points */
    static constexpr float Width = 320.0f;

    /** The height of a row, in points */
    static constexpr float RowHeight = 24.0f;

    /** The space inside the menu's edges, in points */
    static constexpr float Padding = 12.0f;

    /** The title's font size, in points */
    static constexpr float TitleSize = 18.0f;

    /** The rows' font size, in points */
    static constexpr float TextSize = 14.0f;

    /** The hints' font size, in points */
    static constexpr float HintSize = 12.0f;

    /** The UI layer whose style and fonts the menu draws with */
    const class MUIContext& UI;

    /** True while the menu shows its list */
    bool bOpen = false;

    /** The focused scene's index */
    int32 Focused = 0;

    /** The scene picked and not taken yet; IndexNone for none */
    int32 Picked = IndexNone;

    /** The first row shown, so the focused row stays in view on a short picture */
    int32 FirstRow = 0;
};
