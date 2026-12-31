# Outliner and Details

The **Outliner** at the top right lists all that is in the scene. **Details** below it shows the values of what you select.

![The Outliner of an island, with the menu of a crate](Images/Outliner-Menu.png)

## Select

| To | Do this |
| --- | --- |
| Select one entity | Click it, in the Outliner or in the viewport |
| Look at it | Select it and press `F` |
| Add another one | Hold `Ctrl` and click it |
| Select a row of them | Click the first, hold `Shift`, and click the last |
| Select all of the same type | Right-click one and select **Select Same** |

With more than one entity selected, a change in **Details** goes to all of them.

## Keep order in a large scene

An entity can be the parent of others. The children move, turn and disappear with it.

- **Give an entity a parent:** drag its row onto the row of the parent.
- **Put entities together:** select them and press `Ctrl G`. They go under a new entity.
- **Use a folder:** right-click an entity, select **Move to Folder**, and choose or make one. A folder is only for order. It moves nothing, and the game does not know it.

Press `F2` to give an entity a name that says what it is. `Door to the cellar` is easier to find than `Block 27`.

## Find an entity

Type part of its name in **Search entities**. The filter beside it shows only some types:

![The filter of the Outliner. It counts the entities of each type](Images/Outliner-Filter.png)

**Unsaved Changes** shows what you changed since the last save. **Has Problems** shows the entities that the **Problems** panel names.

## Hide what is in the way

Rest the mouse on a row and click the eye. The entity disappears in the editor, but the game still draws it. Select **Visibility > Lock** for a large thing that you often select by mistake, such as the ground.

To turn an entity off in the game too, turn off **Active** at the top of **Details**.

## Change values

| To | Do this |
| --- | --- |
| Change a number | Drag it to the left or right, or click it and type |
| Take back a drag | Press `Esc` before you release the button |
| Set it back | Click the round arrow at its right. It shows only when the value is not the default |
| Find a value | Type part of its name in **Search properties** |
| See the values that you change less often | Click a row such as **4 More** |
| Give the entity something new | Click **Add Component** |

A dot before a row in the Outliner marks an entity that is not saved yet.

## When something is wrong

| You see | Do this |
| --- | --- |
| An entity is missing in the list | Clear the search. Then open the filter and select **Clear Filters** |
| You cannot select it in the viewport | Unlock it: right-click its row, **Visibility > Lock** |
| It is in the game but not in the editor | Click the eye in its row |
| You cannot delete a part of a prefab | Turn it off, or open the prefab and delete it there |

## More

[Editor](../Technical/Editor.md#edit-a-scene) lists all keys. [Prefabs](Prefabs.md) shows how to make one thing and use it many times.
