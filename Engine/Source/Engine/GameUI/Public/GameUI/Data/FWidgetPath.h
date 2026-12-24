#pragma once

#include "Components/Data/FEntityProperty.h"
#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"
#include "World/MEntity.h"

// A property of a component, and the entity that last had it
struct FWidgetSource final
{
    /** The property; without a type for none */
    FEntityProperty Property;

    /** The entity that it was last read from */
    MEntity Entity;

    /** Drawings to wait before it looks for an entity again, after none had the component */
    int32 Wait = 0;
};

// A name that widgets read from a component by itself, such as Health.Current / Health.Max
struct FWidgetPath final
{
    /** The whole name, and what it stands for */
    FWidgetBindingName Binding;

    /** The property it reads */
    FWidgetSource Value;

    /** The property that divides it; without a type when there is none */
    FWidgetSource Whole;
};
