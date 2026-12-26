#pragma once

#include "Core/CoreMinimal.h"

// What the left button does in a graph since it went down
enum class EGraphDrag : uint8
{
    None,    // Nothing
    Area,    // Chooses the parts in an area
    Move,    // Moves the chosen parts
    Link,    // Makes a link from a pin
    Bend,    // Moves a point that a link passes
    Resize,  // Changes the size of a comment
    Dropped, // Nothing more until it goes up, after Esc
};

// What a person did in a graph
enum class EGraphEvent : uint8
{
    None,        // Nothing that changes the graph
    Open,        // Double-clicked the box Id
    Add,         // Asked for a new node at Place
    AddLinked,   // Dropped a link that starts at a pin on the empty canvas at Place
    Link,        // Joined two pins, or a pin and a box
    Move,        // Moved the parts Ids by Place
    Bend,        // Gave the link Id the points Bends
    Resize,      // Gave the comment Id the size Place
    Drop,        // Let go of a drag at Place: From is its type, one of FGraphEditing::DropTypes, and Id is what it carries
    Menu,        // Right-clicked the part Id, or the canvas for an empty Id, at Place. From or To say which pin was under the mouse
};

// What a person did in a graph in this frame
struct FGraphEvent final
{
    /** What it is */
    EGraphEvent Type = EGraphEvent::None;

    /** The part it is about */
    FString Id;

    /** The parts it is about, for Move */
    TArray<FString> Ids;

    /** For a link: the nodes and the names of their pins. A pin is empty for any that fits, and a node for the one to add */
    FString From;
    FString Out;
    FString To;
    FString In;

    /** A place, a way or a size, in points at the zoom 1 */
    FVector2 Place;

    /** The points that a link passes */
    TArray<FVector2> Bends;
};

// What a graph that a person changes needs from the one that keeps it
struct FGraphEditing final
{
    /** Why the link that an event describes cannot be made; empty when it can */
    TFunction<FString(const FGraphEvent& Link)> CanLink;

    /** Draws the field of the property Field of Node, Width pixels wide, at the cursor. It shows Hint while it is empty. May be null */
    TFunction<void(const struct FGraphNodeView& Node, FStringView Field, FStringView Hint, float Width)> DrawField{};

    /** The types of drags that the graph takes */
    TArray<FString> DropTypes;

    /** True when a person can only look */
    bool bReadOnly = false;
};
