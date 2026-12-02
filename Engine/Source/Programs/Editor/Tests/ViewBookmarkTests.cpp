#include "ViewportPanel/Library/FViewBookmarks.h"

#include <doctest/doctest.h>

TEST_CASE("A view bookmark keeps a view of one scene in one slot, and a new one replaces it")
{
    MEditorViewCamera View;
    View.View = EEditorView::Front;
    View.Target = {120.0f, -40.0f, 5.0f};
    View.PixelsPerCentimeter = 0.25f;

    FString Text = FViewBookmarks::Set("", "Scenes/Moon", 3, View);
    const TOptional<MEditorViewCamera> Found = FViewBookmarks::Find(Text, "Scenes/Moon", 3);
    REQUIRE(Found.IsSet());
    CHECK(Found->View == EEditorView::Front);
    CHECK(Found->Target.X == 120.0f);
    CHECK(Found->Target.Y == -40.0f);
    CHECK(Found->PixelsPerCentimeter == 0.25f);

    // Other slots and scenes stay empty; setting the slot again replaces it
    CHECK_FALSE(FViewBookmarks::Find(Text, "Scenes/Moon", 4).IsSet());
    CHECK_FALSE(FViewBookmarks::Find(Text, "Scenes/Arena", 3).IsSet());
    View.View = EEditorView::Top;
    Text = FViewBookmarks::Set(Text, "Scenes/Moon", 3, View);
    Text = FViewBookmarks::Set(Text, "Scenes/Arena", 1, View);
    CHECK(FViewBookmarks::Find(Text, "Scenes/Moon", 3)->View == EEditorView::Top);
    CHECK(FViewBookmarks::GetSlots(Text, "Scenes/Moon") == TArray<int32>{3});
    CHECK(FViewBookmarks::GetSlots(Text, "Scenes/Arena") == TArray<int32>{1});

    // A damaged entry is no bookmark
    CHECK_FALSE(FViewBookmarks::Find("Scenes/Moon|2|1|x|0|0|1|0|0|0", "Scenes/Moon", 2).IsSet());
}
