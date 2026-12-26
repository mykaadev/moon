#pragma once

#include "Core/CoreMinimal.h"

// Something on a timeline: a moment, or a range with a length
struct FTimelineItem final
{
    /** What names it for the one who shows the timeline */
    int32 Id = IndexNone;

    /** The row that it is on, from the top */
    int32 Track = 0;

    /** When it starts, in seconds */
    float Start = 0.0f;

    /** How long it lasts, in seconds; 0 for a moment */
    float Length = 0.0f;

    /** What it says */
    FString Text;

    /** Its color */
    FColor Color;

    /** True while it is chosen */
    bool bChosen = false;

    /** What is wrong with it; empty when all is well */
    FString Problem;
};

// What a timeline shows
struct FTimelineView final
{
    /** How long it is, in seconds */
    float Length = 1.0f;

    /** The time between two places that things snap to, such as a frame; 0 for none */
    float Step = 0.0f;

    /** Where the playhead is, in seconds */
    float Time = 0.0f;

    /** The names of the rows; all empty for rows without names */
    TArray<FString> Tracks;

    /** What lies on the rows */
    TArray<FTimelineItem> Items;
};

// Where an item goes
struct FTimelineChange final
{
    /** The item */
    int32 Id = IndexNone;

    /** Its row */
    int32 Track = 0;

    /** Its start, in seconds */
    float Start = 0.0f;

    /** Its length, in seconds */
    float Length = 0.0f;
};

// A place on a timeline
struct FTimelineSpot final
{
    /** The item there, or IndexNone */
    int32 Id = IndexNone;

    /** The row */
    int32 Track = 0;

    /** The time, in seconds */
    float Time = 0.0f;
};

// What a person did with a timeline in this frame
struct FTimelineEvents final
{
    /** Where the playhead was dragged to, in seconds */
    TOptional<float> Time;

    /** The item that was pressed, or IndexNone for an empty place */
    TOptional<int32> Chosen;

    /** The place that an item is dragged to, in each frame of the drag */
    TOptional<FTimelineChange> Changed;

    /** Where the right button asked for a menu */
    TOptional<FTimelineSpot> Menu;

    /** The empty place that was double-clicked, to add something */
    TOptional<FTimelineSpot> Added;
};

// The part of a timeline that the mouse holds
enum class ETimelinePart : uint8
{
    None,
    Ruler,     // The ruler, which moves the playhead
    Empty,     // A row without an item there
    Body,      // An item, which moves
    StartEdge, // The start of a range
    EndEdge,   // The end of a range
};

// What a timeline keeps from frame to frame
struct FTimelineState final
{
    /** How much larger it is than what fits */
    float Zoom = 1.0f;

    /** The time at its left edge, in seconds */
    float Left = 0.0f;

    /** What the mouse holds */
    ETimelinePart Held = ETimelinePart::None;

    /** The item as it was when the mouse took it */
    FTimelineChange From;

    /** Where the mouse took it */
    FTimelineSpot HeldAt;

    /** True once the mouse moved far enough to drag it */
    bool bMoving = false;

    /** True while an item is dragged, so that the one who shows it saves once, at the end */
    [[nodiscard]] bool IsChanging() const { return bMoving && Held >= ETimelinePart::Body; }
};
