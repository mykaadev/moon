# 12. Automating the Editor

**Guide 12 of 26** · Previous: [Sharing a Game](11-SharingAGame.md) · Next: [A New Place in 3D](13-ANewPlaceIn3D.md)

In this guide, you change a scene without the mouse. This is useful when you must do the same job many times.

Almost everything in the Editor is a **command**. A click on **Save All** runs the command `file.saveAll`, for example. You can run the same commands from a terminal or from a file.

## Before you start

- Use the project from [guide 8](08-MakingAPrefab.md) or later. The examples need its coin prefab.
- Save the scene and close the Editor.
- Build the project, to get its command-line tool. In File Explorer, right-click the `moon` folder and select **Open in Terminal**. In Windows 10, hold `Shift`, right-click and select **Open PowerShell window here**. Then run:

```powershell
Engine\Build.bat --project Projects\CoinPilot
```

## 1. Run one command

Your project has a program called `CoinPilotCLI`. It opens the startup scene without a window, runs your commands, and stops.

1. Give it a shorter name in this terminal:

```powershell
$CLI = "Projects\CoinPilot\Binaries\Development\CoinPilotCLI.exe"
```

2. List the entities of the scene:

```powershell
& $CLI "entity.list"
```

The list has a line for each entity. To see only the coins, search it:

```powershell
& $CLI "entity.list --search=Coin"
```

3. See the commands of this program, then the help of one:

```powershell
& $CLI "help"
& $CLI "help prefab.place"
```

The Editor has more commands, such as `script.expect` in part 3. The page [Commands](../Toolkit/Commands.md) shows how to find and run them in the Editor, and [Command Line](../Technical/CommandLine.md#commands-for-scripts) shows many of them.

## 2. Change the scene

Each text in quotes is one command. Add `-Save` to keep the changes.

1. Add two coins:

```powershell
& $CLI "prefab.place Coin --location=[300, 200, 0]" "prefab.place Coin --location=[300, -200, 0]" -Save
```

2. Open the project in the Editor. The two coins are in the scene.
3. Close the Editor.

With a loop, you can add a whole row:

```powershell
foreach ($Y in -300, -150, 0, 150, 300) {
    & $CLI "prefab.place Coin --location=[-400, $Y, 0]" -Save
}
```

## 3. Run a file in the Editor

The command-line tool draws nothing. To take a picture or to check a menu, run the Editor itself with a file of commands.

1. Make a file called `Check.commands` in the `moon` folder:

```
scene.open Field
script.expect Ship
script.wait --frames=10
capture.screenshot --file=Field.png
```

2. Run it in the Editor, without a window:

```powershell
$env:SDL_VIDEO_DRIVER = "offscreen"
Projects\CoinPilot\Binaries\Development\CoinPilotEditor.exe "-RunFile=Check.commands" "-RunReport=Report.json"
```

The Editor runs one line after the other, then it closes. `script.expect Ship` fails when the scene has no entity called *Ship*. `Report.json` has the result of each line. It and the picture `Field.png` go into the `moon` folder.

The program's exit code is 1 when a line fails. So a script can stop when something is wrong.

> [!TIP]
> To learn the name of a command, search for it in the top bar of the Editor and press `Tab`. The name fills the field.

## Result

You can change and check scenes from a script. [Command line](../Technical/CommandLine.md) lists all the options.

## Next

You finished the first course. The second one is about a 3D game: [Guide 13: A New Place in 3D](13-ANewPlaceIn3D.md)
