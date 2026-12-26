#pragma once

#include "Core/CoreMinimal.h"

// A search on top of an open menu: type to keep the rows that match, the arrows choose, Enter picks
class WUIMenuSearchWidget final
{
public: // Functions
    /** Draws the search with the keyboard in it, then starts the list of rows, this wide */
    explicit WUIMenuSearchWidget(FStringView Hint, float Width);

    /** Ends the list, and says so when no row matched */
    ~WUIMenuSearchWidget();

    WUIMenuSearchWidget(const WUIMenuSearchWidget&) = delete;
    WUIMenuSearchWidget& operator=(const WUIMenuSearchWidget&) = delete;

    /** The words typed; the rows that Shows keeps stay the same while they do */
    [[nodiscard]] const FString& GetText() const;

    /** Whether every typed word is in the text of a row */
    [[nodiscard]] bool Shows(FStringView Text) const;

    /** Marks the row just drawn when the arrow keys are on it; true when Enter picks it */
    [[nodiscard]] bool WasPicked();

private: // Fields
    /** The words and the choice, kept while the menu is open */
    struct FUIMenuSearch& Search;

    /** How many rows this frame has shown */
    int32 Shown = 0;

    /** Whether a key moved the choice in this frame, so its row scrolls into view */
    bool bMoved = false;

    /** Whether Enter was pressed in this frame */
    bool bEnter = false;
};
