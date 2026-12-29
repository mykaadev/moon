#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// A place on an outline: one of its points, or a place on the side after one
struct FOutlineSpot final
{
    /** The component that has the outline; null for no place */
    const struct FComponentType* Type = nullptr;

    /** Its list of points */
    const struct FPropertyInfo* Property = nullptr;

    /** The point, or the one that the side starts at */
    int32 Point = IndexNone;

    /** True on a side, where a new point can go */
    bool bSide = false;

    /** Where it is on the plane, from the entity and without its turn */
    FVector2 Place;

    /** True when it is the point Index of Of */
    [[nodiscard]] bool IsPoint(const struct FPropertyInfo* Of, int32 Index) const { return Property == Of && Point == Index && !bSide; }
};

// What the handles of outlines remember
struct FOutlineHandlesData final
{
    /** The entity whose outlines have handles; invalid for none */
    FEntity Entity;

    /** The selected point; nowhere for none */
    FOutlineSpot Selected;

    /** The place under the mouse */
    FOutlineSpot Hover;

    /** True while the selected point follows the mouse */
    bool bDragging = false;

    /** From the mouse to the dragged point when it was taken */
    FVector2 Grip;
};
