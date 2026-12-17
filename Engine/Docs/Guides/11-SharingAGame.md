# 11. Sharing a Game

**Guide 11 of 13** · Previous: [Testing and Profiling](10-TestingAndProfiling.md) · Next: [Automating the Editor](12-AutomatingTheEditor.md)

In this guide, you pack CoinPilot into one file that you can give to a friend.

Until now, you used the **Development** configuration, which has tools for you. A player needs the **Shipping** configuration. It is smaller and faster, and it has no console and no Editor.

## Before you start

- Finish the game from [guide 9](09-ShowingAScore.md).
- Save the scene and close the Editor.

## 1. Build for Shipping

1. Run this in the `moon` folder:

```bat
Engine\Build.bat Shipping --project Projects\CoinPilot
```

The first Shipping build compiles the engine again, so it takes some minutes. The game goes into `Projects\CoinPilot\Binaries\Shipping`. This works for a project without C++ code too.

## 2. Collect the files

The game looks for its content two folders above itself. The second `Content` folder, beside the game, has the files that come with the modules of moon. So the folders must stay in this order:

```
CoinPilot/
├─ CoinPilot.project
├─ Content/
└─ Binaries/Shipping/
   ├─ CoinPilot.exe
   ├─ Content/
   └─ ThirdPartyNotices.txt
```

1. Make a new folder called `CoinPilot` on your desktop.
2. Copy `CoinPilot.project` and the folder `Content` into it. If your project has a `Config` folder, copy it too.
3. Make the folder `Binaries` in it, and copy the folder `Shipping` into that.

> [!IMPORTANT]
> Always include `ThirdPartyNotices.txt`. It has the licenses of the libraries in your game, and those licenses say that you must include them. The font's license is already in `Content/Fonts`.

## 3. Try it

1. Double-click `Binaries\Shipping\CoinPilot.exe` in the new folder.
2. Collect some coins.
3. Press `Escape`.

## 4. Pack it

1. Right-click the new folder.
2. Select **Compress to**, then **ZIP File**.

Send `CoinPilot.zip` to your friend. After your friend unpacks it, the game starts from `Binaries\Shipping\CoinPilot.exe`.

Your friend needs Windows 10 or 11 and a graphics card that supports Vulkan. There is nothing to install.

## Result

Somebody else can play your game. That is the end of CoinPilot: you made a game from nothing and shared it. [Build system](../Technical/BuildSystem.md) tells you more about the configurations.

The last two guides are about other parts of moon.

## Next

[Guide 12: Automating the Editor](12-AutomatingTheEditor.md)
