# Data Files

Swords, enemies, potions: a game has many things of the same kind that differ only in their values. A data table keeps all of them in one file, with a row for each.

![The table Items in its tab. Each row is an item with its price, rarity, color and picture, and the values of the chosen row are on the right](Images/DataFiles-Table.png)

The picture shows the items of the project Sandbox.

## Say what a thing has

This needs a few lines of C++, one time for each kind:

```cpp
#pragma once

#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// An item, as a row of a table holds it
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

## Make a table

1. In the **Content Browser**, right-click the empty ground, select **New**, then **Data Table**.
2. Type a name, such as `Items`, and press `Enter`.
3. Double-click it, and choose what each row holds, here **Item**. The first row is there.
4. Press `F2` and give the row a name, such as `Sword`.

## Work with the rows

Click a row, and all its values show on the right. You can also change a value right in the table. Every change is saved at once, and `Ctrl Z` takes it back.

| To do this | Do this |
| --- | --- |
| Add a row | Click **New Row** |
| Choose several rows | Hold `Ctrl` or `Shift` while you click |
| Rename a row | `F2`, or double-click its name |
| Copy a row to a new one | `Ctrl D` |
| Delete rows | `Delete`. When something uses one, a line over the table says what, and asks you first |
| Change the order | Right-click a row, then **Move Up** or **Move Down** |
| Find a row | Type in the search. It looks at the names and at all values |
| Sort | Click the name of a column. Click again to turn the order around, and once more for the order of the file |

## Use a spreadsheet

You can change many rows at once in Excel or Google Sheets:

1. Click the button with three dots over the table, then **Copy All Rows**.
2. Paste into the spreadsheet, and change what you like. You can also add lines.
3. Copy the cells there, with the first line that names the columns.
4. Click a row of the table, and press `Ctrl V`.

A row with a name that is already in the table gets the new values, and another name makes a new row. When a cell has a value that does not fit, nothing changes, and a message tells you which cell it is.

![The menu of the table is open, with Copy All Rows and Paste Rows](Images/DataFiles-Menu.png)

## Tables or single files

Each row is an asset, just like a file. Give a component of your game a field for a data asset, and choose a row for it, such as `Items/Sword`. Your code then reads the values. See [Make your own data type](../Technical/Assets.md#make-your-own-data-type) for both.

So you can change your mind at any time, and everything that uses a row keeps working:

| To do this | Do this |
| --- | --- |
| Turn a folder of data files into a table | Right-click the folder in the **Content Browser**, then **Put into One Table** |
| Put one more file into a table | Drag it onto the table in the **Content Browser** |
| Take a row out | Right-click the row, then **Move Out to a File** |
| Turn a table into files | Right-click the table, then **Turn into Files** |

A single file is good for something big that one person works on for a long time. Its tab also shows a table, of all files of the same kind.

## When something is wrong

| You see | Do this |
| --- | --- |
| Your struct is not in the list | Register it, build, and open the editor again |
| A file does not go into the table | All rows of a table are of the same kind. Make another table for it |
| **Move Up** is gray | Clear the search and the sorted column first. **Keep This Order** in the menu with three dots saves the sorted order |
| A new property is empty in old rows | Rows keep only what you changed. Set its value in the table, or give it a good default in C++ |
| You renamed a property, and its values are gone | Rename it in the `.asset` file too |

## More

[Assets](../Technical/Assets.md) explains all about files in `Content`. To change many assets of any type at once, see [Commands](Commands.md).
