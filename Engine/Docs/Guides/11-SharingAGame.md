# 11. Sharing a Game

**Guide 11 of 26** · Previous: [Testing and Profiling](10-TestingAndProfiling.md) · Next: [Automating the Editor](12-AutomatingTheEditor.md)

In this guide, you make a zip of CoinPilot that a friend can play.

## Before you start

- Finish the game from [guide 9](09-ShowingAScore.md).

## 1. Zip it

1. Click **Development**, at the top right of the Editor, and select **Zip Project**.
2. Wait for the notice *CoinPilot is ready to share.* The first time takes longer than the next ones.
3. Click **Show Zip**.

Send `CoinPilot 0.1.0.zip` to your friend. The name has the title and the version of the game.

The editor saves everything first. Then it builds the game for players: smaller and faster, without the command bar and the editor. At the end it starts the copy for a moment, so you know that it works.

If it finds a problem, it stops and tells you what to fix.

## 2. Play it

Your friend does this, and you can try it too:

1. Unpack the zip.
2. Double-click `CoinPilot.exe`.

Your friend needs Windows 10 or 11 and a graphics card that supports Vulkan. There is nothing to install.

> [!IMPORTANT]
> Leave `ThirdPartyNotices.txt` in the folder. It has the licenses of the libraries in your game, and those licenses say that you must include them.

The files of your game are packed into one, in the folder `Packs`. To encrypt it, or to split the game into parts, see [Packing a Game](../Toolkit/PackingAGame.md).

## 3. Give it a name and an icon

Your friend sees the name of the project and a plain icon. To choose your own:

1. Select **Edit > Settings > General**.
2. Set **Title**, **Icon** and **Version**. The icon is a picture of your project, such as Sprites/Ship.
3. Share the game again.

## Result

Somebody else can play your game. That is the end of CoinPilot: you made a game from nothing and shared it. [Build system](../Technical/BuildSystem.md) tells you more about the configurations.

The last guide is about another part of moon.

## Next

[Guide 12: Automating the Editor](12-AutomatingTheEditor.md)
