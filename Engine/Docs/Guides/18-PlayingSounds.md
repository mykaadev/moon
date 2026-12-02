# 18. Playing Sounds

**Guide 18 of 18** · Previous: [17. Making Things Collide](17-MakingThingsCollide.md) · [All guides](../README.md#guides)

Sounds tell the player what happened without a word: a blip for each piece of ore, a thud when the ship bumps a rock. In this guide you add a sound to a project, hear it in the editor, play it from game code once and in a loop, and tie a sound to what the physics reports.

You need: a project with a game class and content, as in [guide 4](04-AddingContent.md), and bodies that collide, as in [guide 17](17-MakingThingsCollide.md). [Audio](../Reference/Audio.md) describes every call.

## 1. Add a sound

A sound is a `.wav` or an `.ogg` file. Put one in your project's `Content` folder, such as `Content/Sounds/Bump.wav`, or press **Import** in the editor's Content Browser and pick it. The editor, the command-line tool and the Launcher's build give it a `.meta` file with its id, as any other asset. Plain 16-bit WAV files, mono or stereo, are the usual choice.

## 2. Hear it in the editor

Find the sound in the Content Browser: its tile says **SOUND**, and selecting it shows its length. **Double-click it** to hear it, or right-click it and choose **Play Sound**.

## 3. Load it with the game's data

A game names its sounds in its startup data, as it names its sprites. Copy the id from the sound's `.meta` file, or right-click the sound and choose **Copy GUID**:

```toml
# Content/GameData.toml
[Sounds]
Bump = "4d8acaa1-e299-4ee4-916c-b6b88006d3e9"
```

Load it once, when the game starts, and keep it:

```cpp
// In OnStart
const TResult<FAssetId> Id = Application.GetStartupData()->GetAssetId("Sounds.Bump");
TResult<TSharedPtr<MSound>> Loaded = Application.GetAssets().LoadSound(Id.GetValue());
BumpSound = Loaded.StealValue();    // a TSharedPtr<MSound> member
```

## 4. Play it

Play it once, at the volume you want:

```cpp
Application.GetAudio().Play(BumpSound, {.Volume = 0.8f});
```

A sound that lasts as long as something goes on, such as an engine, is a loop. Keep its handle, and stop it when the thing ends:

```cpp
if (bThrusting && !Audio.IsPlaying(Engine))
{
    Engine = Audio.Play(EngineSound, {.Volume = 0.5f, .bLoop = true});
}
else if (!bThrusting)
{
    Audio.Stop(Engine);    // does nothing when it does not play
}
```

## 5. Play a sound when bodies touch

The physics reports the bodies that began to touch in each step. A [scene subsystem](../Reference/World.md#subsystems) in the `PostPhysics` group reads them all in one loop and plays a bump for each ball that touched something, a ball being an entity with the `MBallHits` behaviour of [guide 17](17-MakingThingsCollide.md):

```cpp
class MBumpSounds final : public MSubsystem
{
public:
    MBumpSounds(MAudio& InAudio, TSharedPtr<MSound> InSound) : Audio(InAudio), Sound(MoveTemp(InSound)) {}

    void OnFixedUpdate(MWorld& World, float) override
    {
        for (const FContact2D& Contact : World.GetSubsystem<MPhysics2D>()->GetContacts())
        {
            if (Contact.A.FindBehaviour<MBallHits>() != nullptr || Contact.B.FindBehaviour<MBallHits>() != nullptr)
            {
                Audio.Play(Sound, {.Volume = 0.7f});
            }
        }
    }

private:
    MAudio& Audio;
    TSharedPtr<MSound> Sound;
};

// In OnStart
World.AddSubsystem<MBumpSounds>(ETickGroup::PostPhysics, Application.GetAudio(), BumpSound);
```

Rules never play sounds themselves: the sound follows what the rules did. So tests of the rules stay silent, and the sounds can change without touching the rules.

## 6. Change the volume

Every sound plays at the master volume, the setting `audio.Volume`. Change it in **Edit → Project Settings**, or in the console while the game runs:

```text
audio.Volume 0.3
```

When the editor's Play stops, every sound stops with the play world.

## Next

This is the last guide. [Audio](../Reference/Audio.md) describes every call and what happens without an audio device.
