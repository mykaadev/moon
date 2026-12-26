#pragma once

#include "Core/CoreMinimal.h"

// A long list whose rows out of view are left empty. In a table with a few hundred rows, LUILibrary::IsRowVisible does it
class WUILongListWidget final
{
public: // Functions
    WUILongListWidget() = delete;

    /** Leaves the row that comes next, Height pixels tall, empty when it is scrolled out of view; false when it has to be drawn */
    [[nodiscard]] static bool SkipRow(float Height);

    /** SkipRow for a row that LUILibrary::MenuItem draws */
    [[nodiscard]] static bool SkipMenuItem();

    /** For a list that starts here and copies only the rows it draws: the rows in view, by the first one and how many,
        when each takes Height pixels with the space under it. The list may have fewer rows */
    static void FindRows(float Height, int32& OutFirst, int32& OutCount);

    /** Leaves the next Count rows empty, each Height pixels tall with the space under it */
    static void LeaveRows(int32 Count, float Height);

    /** For a table of Count rows as LUILibrary::TableRow makes them, called after its header: the rows in view, by the first one and how
        many. Shown, the index of a row, scrolls into view unless it is IndexNone */
    static void FindTableRows(int32 Count, int32 Shown, int32& OutFirst, int32& OutCount);

    /** Leaves the next Count rows of a table empty */
    static void LeaveTableRows(int32 Count);

    /** Call after the rows of a list that scrolls sideways: keeps it as wide as the widest row drawn since InOutWidth was 0,
        in letter sizes, as the rows out of view have no width */
    static void KeepWidth(float& InOutWidth);
};
