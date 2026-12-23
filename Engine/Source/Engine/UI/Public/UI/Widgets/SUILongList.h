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
};
