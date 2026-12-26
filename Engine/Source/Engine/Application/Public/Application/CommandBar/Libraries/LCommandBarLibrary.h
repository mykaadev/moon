#pragma once

#include "Application/CommandBar/Types/FCommandBarData.h"
#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

// The command bar's logic: opening, the keys in its search, and running rows
class LCommandBarLibrary final
{
public: // Functions
    LCommandBarLibrary() = delete;

    /** Asks the bar to open in the next frame with the search Query */
    static void RequestOpen(FCommandBarData& Data, FStringView Query = {});

    /** Opens a requested bar, freeing the mouse for it; call once per frame */
    static void Update(FCommandBarData& Data, class MApplication& Application);

    /** Closes the bar and gives back a mouse that opening it freed */
    static void Close(FCommandBarData& Data, class MApplication& Application);

    /** True once when the search must take the keyboard */
    [[nodiscard]] static bool TakeFocus(FCommandBarData& Data);

    /** Sets the search text; the first row is chosen again */
    static void SetQuery(FCommandBarData& Data, FStringView Text);

    /** The rows of the search, found again only when it changed */
    [[nodiscard]] static const TArray<FCommandBarItem>& GetItems(FCommandBarData& Data, TArrayView<class MCommandBarSource* const> Sources);

    /** What the search looks through, such as "Commands" after a >; empty for everything */
    [[nodiscard]] static FString GetScope(const FCommandBarData& Data, TArrayView<class MCommandBarSource* const> Sources);

    /** True once after the arrow keys moved the choice, so its row scrolls into view */
    [[nodiscard]] static bool TakeMoved(FCommandBarData& Data);

    /** Moves the choice with Up and Down, and gives the text that Tab, or Up in an empty search, puts in */
    [[nodiscard]] static TOptional<FString> OnKey(FCommandBarData& Data, TArrayView<class MCommandBarSource* const> Sources, EUIFieldKey Key);

    /** Clears the search; true when it was empty, so the bar closes */
    [[nodiscard]] static bool GoBack(FCommandBarData& Data);

    /** Runs the chosen row; false when it put text in the search, which then stays open */
    [[nodiscard]] static bool Run(FCommandBarData& Data, TArrayView<class MCommandBarSource* const> Sources, class MCommandRegistry* Commands);

    /** Shows the chosen row where it is kept; false when no source can */
    [[nodiscard]] static bool Browse(FCommandBarData& Data, TArrayView<class MCommandBarSource* const> Sources);

    /** Keeps what a run said, to show under the bar for a while */
    static void SetMessage(FCommandBarData& Data, const TResult<FString>& Message);

    /** The message while it shows, or empty */
    [[nodiscard]] static FStringView GetMessage(const FCommandBarData& Data);

private:
    /** Puts Text first in List, once, and keeps the first Most */
    static void PutFirst(TArray<FString>& List, const FString& Text, int32 Most);

    /** The line Tab writes for Item, if any */
    [[nodiscard]] static TOptional<FString> GetFill(const struct FCommandBarItem& Item);

private: // Constants
    /** How long a message shows, in seconds */
    static constexpr double MessageSeconds = 4.0;
};
