# Content Browser

All pictures, models, sounds, scenes and other files of your game are **assets**. The **Content Browser** at the bottom of the editor shows them. The folders on the left are the folders in `Content` of your project.

![The Content Browser with the folder Things. The material Wood is selected, and the right side shows what uses it](Images/ContentBrowser-Panel.png)

Press `Ctrl Space` to open it from anywhere, and to close it again.

## Bring a file in

1. Open the folder where the file must go.
2. Drag the file from File Explorer onto the editor, or click **Import…**.

The file becomes an asset, and the game uses the asset only. Keep your own file: when you change it later, right-click the asset and select **Replace File…**. The settings of the asset stay, and all that uses it shows the new version.

To make a new asset, right-click the empty ground and select **New**, then a type such as **Material**.

## Use an asset

| To | Do this |
| --- | --- |
| Open it | Double-click it. A scene replaces the open one, and all others open in a tab |
| Put it in the scene | Drag it into the viewport |
| Give it to a field | Drag it onto the field in **Details** |
| See what uses it | Click it once, and look at the right side |

## Keep order

![The menu of an asset, with Open, Rename, Move and Delete](Images/ContentBrowser-Menu.png)

Rename and move assets as you like. Each asset has an id that never changes, so all that uses it still finds it. Do this in the Content Browser or in File Explorer.

| To | Do this |
| --- | --- |
| Rename | Press `F2` |
| Move | Select **Move…**, or press `Ctrl X`, open the other folder, and press `Ctrl V` |
| Copy | Press `Ctrl D` |
| Change a value of many at once | Select them with `Ctrl` held, right-click one, and select **Edit Together** |
| Take back the last change of a file | Click the Content Browser and press `Ctrl Z` |

When you delete an asset that something uses, the editor asks first and lists what uses it.

## Find something

- Type part of the name in **Search assets**. It looks in all folders.
- Click the filter beside it to see only one type, such as sounds.
- Press `Ctrl B` with an entity selected. The Content Browser shows its asset.

## When something is wrong

| You see | Do this |
| --- | --- |
| "This folder is empty." | Import a file, or select another folder on the left |
| "Nothing here matches." | Clear the search, or select **Clear Filters** in the filter |
| A file in the folder that does not show | moon cannot read this type. [Assets](../Technical/Assets.md) lists the types |
| A new asset has no name to look for in code | Right-click it and select **Copy Path**, or search **Copy Asset Id** in the top bar |

## More

- [Assets](../Technical/Assets.md) explains what is in the files, and how to make a type of your own.
- The [Reference Viewer](ReferenceViewer.md) shows what uses an asset as a picture.
