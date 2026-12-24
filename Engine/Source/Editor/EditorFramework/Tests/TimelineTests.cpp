#include "Timeline/Library/FTimelines.h"

#include <doctest/doctest.h>

/** A timeline of a second with a frame each tenth, and three rows */
static FTimelineView MakeView()
{
    FTimelineView View;
    View.Length = 1.0f;
    View.Step = 0.1f;
    View.Tracks = {"", "", ""};
    return View;
}

/** A range on the second row from 0.2 to 0.5 */
static FTimelineChange MakeRange()
{
    FTimelineChange Range;
    Range.Id = 7;
    Range.Track = 1;
    Range.Start = 0.2f;
    Range.Length = 0.3f;
    return Range;
}

TEST_CASE("Timelines: a drag snaps to frames, stays inside and keeps the length")
{
    const FTimelineView View = MakeView();
    FTimelineChange To = FTimelines::Drag(View, MakeRange(), ETimelinePart::Body, 0.17f, 1, false);
    CHECK(To.Id == 7);
    CHECK(To.Track == 2);
    CHECK(To.Start == doctest::Approx(0.4f));
    CHECK(To.Length == doctest::Approx(0.3f));

    // Alt puts it between two frames
    CHECK(FTimelines::Drag(View, MakeRange(), ETimelinePart::Body, 0.17f, 0, true).Start == doctest::Approx(0.37f));

    // Neither out of the time nor out of the rows
    To = FTimelines::Drag(View, MakeRange(), ETimelinePart::Body, 5.0f, 9, false);
    CHECK(To.Start == doctest::Approx(0.7f));
    CHECK(To.Track == 2);
    To = FTimelines::Drag(View, MakeRange(), ETimelinePart::Body, -5.0f, -9, false);
    CHECK(To.Start == 0.0f);
    CHECK(To.Track == 0);
}

TEST_CASE("Timelines: the ends of a range move alone, and a step stays between them")
{
    const FTimelineView View = MakeView();
    FTimelineChange To = FTimelines::Drag(View, MakeRange(), ETimelinePart::StartEdge, -0.12f, 1, false);
    CHECK(To.Start == doctest::Approx(0.1f));
    CHECK(To.Length == doctest::Approx(0.4f));
    CHECK(To.Track == 1);
    To = FTimelines::Drag(View, MakeRange(), ETimelinePart::StartEdge, 3.0f, 0, false);
    CHECK(To.Start == doctest::Approx(0.4f));
    CHECK(To.Length == doctest::Approx(0.1f));
    To = FTimelines::Drag(View, MakeRange(), ETimelinePart::EndEdge, 3.0f, 0, false);
    CHECK(To.Start == doctest::Approx(0.2f));
    CHECK(To.Length == doctest::Approx(0.8f));
    CHECK(FTimelines::Drag(View, MakeRange(), ETimelinePart::EndEdge, -3.0f, 0, false).Length == doctest::Approx(0.1f));
}

TEST_CASE("Timelines: the time under the mouse stays there while the view gets larger")
{
    const FTimelineView View = MakeView();
    FTimelineState State;
    const float Width = 400.0f;
    FTimelines::Zoom(View, State, Width, 300.0f, 2.0f);
    CHECK(State.Zoom == 2.0f);
    CHECK(State.Left + 300.0f / FTimelines::GetScale(View, State, Width) == doctest::Approx(0.75f));
    FTimelines::Scroll(View, State, 9.0f);
    CHECK(State.Left == doctest::Approx(0.5f));
    FTimelines::Zoom(View, State, Width, 0.0f, 0.1f);
    CHECK(State.Zoom == 1.0f);
    CHECK(State.Left == 0.0f);

    // Numbers on whole steps, with room between them
    CHECK(FTimelines::GetRulerStep(0.1f, 400.0f, 44.0f) == doctest::Approx(0.2f));
    CHECK(FTimelines::GetRulerStep(0.1f, 40.0f, 44.0f) == doctest::Approx(2.0f));
}
