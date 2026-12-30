# Data Files

Swords, enemies, potions: a game has many things of the same kind that differ only in their values. A data file holds the values of one of them, and its tab shows all of them as one table.

![The data file Iron in its tab. All items are in a table with their price, rarity, color and picture, and the values of Iron are on the right](Images/DataFiles-Table.png)

The picture shows the items of the project Sandbox.

## Say what a thing has

This needs a few lines of C++, one time for each kind:

```cpp
#pragma once

#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// An item, as a data file holds it
struct FItem final
{
    /** The name that the player sees */
    MPROPERTY(EditAnywhere)
    FString Title;

    /** What it costs */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Price = 10;
};
```

Build the project. [Make your own data type](../Technical/Assets.md#make-your-own-data-type) shows where to register the struct. The comment over a property becomes its help text in the editor.

## Make the first one

1. In the **Content Browser**, right-click the empty ground, select **New**, then **Data**.
2. Type a name, such as `Sword`, and press `Enter`.
3. Double-click it, and choose what it holds, here **Item**.
4. Fill in the values on the right.

## Make the others

Click the button **New Item** over the table. The new file lands beside the first one.

In the table you see all files of this kind, wherever they are, and can change each value right there. This is the quick way to compare prices. Every change is saved at once, and `Ctrl Z` takes it back.

## Use it

Give a component of your game a field for a data file, and drag the file into it. Your code then reads the values. See [Make your own data type](../Technical/Assets.md#make-your-own-data-type) for both.

## When something is wrong

| You see | Do this |
| --- | --- |
| Your struct is not in the list | Register it, build, and open the editor again |
| A new property is empty in old files | Files keep only what you changed. Set its value in the table, or give it a good default in C++ |
| You renamed a property, and its values are gone | Rename it in the `.asset` files too |

## More

[Assets](../Technical/Assets.md) explains all about files in `Content`. To change many assets of any type at once, see [Commands](Commands.md).
