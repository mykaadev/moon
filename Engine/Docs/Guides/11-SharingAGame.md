# 11. Sharing a Game

**Guide 11 of 13** · Previous: [Testing and Profiling](10-TestingAndProfiling.md) · Next: [Automating the Editor](12-AutomatingTheEditor.md)

In this guide, you make a zip of CoinPilot that a friend can play.

## Before you start

- Finish the game from [guide 9](09-ShowingAScore.md).

## 1. Share it

1. In the editor, select **Build > Share Game**.
2. Wait for the notice *CoinPilot.zip is ready to share*. The first time takes a few minutes, the next ones some seconds.
3. Click **Open Folder**.

Send `CoinPilot.zip` to your friend.

The editor saves everything first. Then it builds the game for players: smaller and faster, without the console and the editor. At the end it starts the copy for a moment, so you know that it works.

If it finds a problem, it stops and tells you what to fix.

## 2. Play it

Your friend does this, and you can try it too:

1. Unpack the zip.
2. Double-click `CoinPilot.exe`.

Your friend needs Windows 10 or 11 and a graphics card that supports Vulkan. There is nothing to install.

> [!IMPORTANT]
> Leave `ThirdPartyNotices.txt` in the folder. It has the licenses of the libraries in your game, and those licenses say that you must include them.
## Result

Somebody else can play your game. That is the end of CoinPilot: you made a game from nothing and shared it. [Build system](../Technical/BuildSystem.md) tells you more about the configurations.

The last two guides are about other parts of moon.

## Next

[Guide 12: Automating the Editor](12-AutomatingTheEditor.md)
