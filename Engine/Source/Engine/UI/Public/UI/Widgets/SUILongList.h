#pragma once

#include "CoreMinimal.h"

// A long list outside a table, whose rows out of view are left empty. In a table, SUI::IsRowVisible does it
class SUILongList final
{
public: // Functions
    SUILongList() = delete;

    /** Leaves the row that comes next, Height pixels tall, empty when it is scrolled out of view; false when it has to be drawn */
    [[nodiscard]] static bool SkipRow(float Height);

    /** SkipRow for a row that SUI::MenuItem draws */
    [[nodiscard]] static bool SkipMenuItem();

    /** For a list that starts here and copies only the rows it draws: the rows in view, by the first one and how many,
        when each takes Height pixels with the space under it. The list may have fewer rows */
    static void FindRows(float Height, int32& OutFirst, int32& OutCount);

    /** Leaves the next Count rows empty, each Height pixels tall with the space under it */
    static void LeaveRows(int32 Count, float Height);

    /** Call after the rows of a list that scrolls sideways: keeps it as wide as the widest row drawn since InOutWidth was 0,
        in letter sizes, as the rows out of view have no width */
    static void KeepWidth(float& InOutWidth);
};
