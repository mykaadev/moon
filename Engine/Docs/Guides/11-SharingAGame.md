# 11. Sharing a Game

**Guide 11 of 13** · Previous: [Testing and Profiling](10-TestingAndProfiling.md) · Next: [Automating the Editor](12-AutomatingTheEditor.md)

In this guide, you pack CoinPilot into one file that you can give to a friend.

Until now, you used the **Development** configuration, which has tools for you. A player needs the **Shipping** configuration. It is smaller and faster, and it has no console and no Editor.

## Before you start

- Finish the game from [guide 9](09-ShowingAScore.md).
- Save the scene and close the Editor.

## 1. Build for Shipping

1. Run this in the `moon` folder:

```sh
Engine/Build.sh Shipping --project Projects/CoinPilot
```

The first Shipping build compiles the engine again, so it takes some minutes. The game goes into `Projects/CoinPilot/Binaries/Shipping`.

## 2. Collect the files

The game looks for its content two folders above itself. The second `Content` folder, beside the game, has the files that come with the modules of moon. So the folders must stay in this order:

```
CoinPilot/
├─ CoinPilot.project
├─ Content/
└─ Binaries/Shipping/
   ├─ CoinPilot
   ├─ Content/
   └─ ThirdPartyNotices.txt
```

1. Copy the files into a new folder:

```sh
mkdir -p ~/Share/CoinPilot/Binaries/Shipping
cd Projects/CoinPilot
cp -r CoinPilot.project Content ~/Share/CoinPilot/
cp -r Binaries/Shipping/CoinPilot Binaries/Shipping/Content Binaries/Shipping/ThirdPartyNotices.txt ~/Share/CoinPilot/Binaries/Shipping/
cd ../..
```

2. If your project has a `Config` folder, copy it next to `Content`.

> [!IMPORTANT]
> Always include `ThirdPartyNotices.txt`. It has the licenses of the libraries in your game, and those licenses say that you must include them. The font's license is already in `Content/Fonts`.

## 3. Try it

1. Start the copy:

```sh
~/Share/CoinPilot/Binaries/Shipping/CoinPilot
```

2. Collect some coins.
3. Press `Escape`.

## 4. Pack it

1. Make one file from the folder:

```sh
tar -czf ~/Share/CoinPilot.tar.gz -C ~/Share CoinPilot
```

Send `CoinPilot.tar.gz` to your friend. After your friend unpacks it, the game starts from `Binaries/Shipping/CoinPilot`.

Your friend needs these things:

- A Linux computer with a Vulkan driver.
- A system as new as yours. The game uses the C++ library of the system, and an old one does not work.

## Result

Somebody else can play your game. That is the end of CoinPilot: you made a game from nothing and shared it. [Build system](../Technical/BuildSystem.md) tells you more about the configurations.

The last two guides are about other parts of moon.

## Next

[Guide 12: Automating the Editor](12-AutomatingTheEditor.md)
