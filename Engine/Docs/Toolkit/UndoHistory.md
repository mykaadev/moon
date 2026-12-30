# Undo and History

`Ctrl Z` takes back your last change, and `Ctrl Y` makes it again. The **History** panel shows all changes in a list, so you can go back many steps with one click.

![The History panel with the changes of a scene. The last ones are undone and show above the line](Images/History-Panel.png)

## Go back to a point

1. Press `Ctrl H`. The newest change is at the top.
2. Double-click a change. The editor takes back all that came after it.
3. Look at the result. To go forward again, double-click a change above the line **you are here**.

As soon as you change something new, the changes above the line are gone.

Click a change once to see the commands that it is made of. You can use the same commands in a script.

The word before each change says who made it:

| Word | Who |
| --- | --- |
| **You** | You, with the mouse or the keys |
| **Console** | A command that you typed |
| **Script** | A file of commands |
| **AI** | An AI program. See [AI Assistants](AIAssistants.md) |

## Each tab has its own history

The scene, a prefab, a material and a graph each have their own list. `Ctrl Z` works on the tab in front, and the panel shows its list. When you close the tab of an asset, its list is gone, but the file keeps the changes.

A change of a file in the **Content Browser**, such as a new name or a delete, has a list of its own too: click the Content Browser, then press `Ctrl Z`.

## What has no undo

- What happens while the game plays. When you stop, the scene is as before. The editor offers to keep the values that you changed by hand.
- The **Settings**. Each has a button for its default.

## When something is wrong

| You see | Do this |
| --- | --- |
| `Ctrl Z` changes nothing | The cursor is in a field, or another tab is in front. Press `Esc`, click the viewport and try again |
| The list is empty | You did not change anything in this tab since it opened |
| Work is missing after a crash | Open the project again. The editor offers the last copy, which it makes every two minutes |

## More

[Editor](../Technical/Editor.md#save-and-undo) explains saving, and what happens when another program changes your files.
