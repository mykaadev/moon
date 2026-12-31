# Audio

The engine plays sound effects and music from `.wav` and `.ogg` files. A sound can have a place in the scene: walls then muffle it, it comes through open doors, it bounces, and caves and halls ring. All of it works the same in 2D and in 3D scenes. A behavior plays sounds through `SSoundPlayerSubsystem`, which belongs to the world. For music and menus, use `SAudioSubsystem`, a subsystem of the session: `Application.GetSubsystem<SAudioSubsystem>()`. It runs after each frame's world, also when no world runs.

## Play a sound

### 1. Add the sound file

Put the file in the `Content` folder of your project, for example `Content/Sounds/Hit.wav`. The editor makes it an [asset](Assets.md).

### 2. Add a property

A sound cue is a sound and how it plays: its volume, its pitch, how different it is each time, its bus and how far it carries. Add one to your behavior:

```cpp
#include "Audio/Types/FSoundCue.h"

MPROPERTY(EditAnywhere, Category("Sounds"))
FSoundCue HitSound;
```

Then select the sound in **Details**, and set its volume.

### 3. Play it

```cpp
#include "Audio/Subsystems/SSoundPlayerSubsystem.h"

if (SSoundPlayerSubsystem* const Sounds = GetWorld().FindSubsystem<SSoundPlayerSubsystem>())
{
    Sounds->Play(HitSound);
}
```

You can play the same sound many times at once. When a sound cannot be read, the log says so once, and the game tries it again after its file changed.

## Common tasks

### Loop a sound

For a sound that continues while something happens, such as an engine, keep a handle as a member. Then call `SetLooping` in each update:

```cpp
// In the header, in your behavior
FSoundHandle EngineLoop;

// In OnUpdate
Sounds->SetLooping(EngineLoop, EngineSound, bThrust);
```

`EngineSound` is an `FSoundCue`, and `Sounds` is an `SSoundPlayerSubsystem*` member that you find in `OnSetup`. The loop starts when the last argument becomes true and stops when it becomes false. Also stop it in `OnDisable`, or it continues when the entity goes away:

```cpp
void BShipBehavior::OnDisable()
{
    if (Sounds != nullptr)
    {
        Sounds->SetLooping(EngineLoop, EngineSound, false);
    }
}
```

### Put a sound in the scene

Add a **Sound** component to an entity, and select the sound. It plays while **Plays** is on, and goes where the entity goes. No code is needed for a fire, a river or a radio.

| Value | Meaning |
| --- | --- |
| Sound | The sound cue. Its **Reach** says how far it carries |
| Plays | Turn it on or off while the game runs. A sound that does not loop plays once each time you turn it on |
| Loops | Repeat it |
| Everywhere | As loud wherever the listener is, such as music |
| Walls Count | Off: walls do nothing to this sound |

### Play a sound at a place

```cpp
Sounds->PlayAt(EngineSound, GetEntity());
Sounds->Play(HitSound, Contact.Point);
```

`PlayAt` follows the entity while it plays. `Play` with a place stays there. Give the place in the world, also in a 2D scene.

**Reach** of the cue says how far the sound carries: it has full volume up to **Near**, and nobody hears it beyond **Far**.

### Choose who hears

The camera hears. To hear from the character instead, such as with a camera high above it, add a **Sound Listener** to the character. Left and right stay those of the picture, unless you turn off **Faces Like Camera**. Set **Offset** to where the ears are, such as `(0, 0, 160)` for a character whose place is at its feet.

In a 2D scene, the listener is in front of the picture. A sound at the right of the picture is at the right, and the distance on the plane says how loud it is.

### Let walls change the sounds

Everything with a collider counts, in 2D and in 3D:

| What | What one hears |
| --- | --- |
| A wall between the listener and the sound | The sound is softer and dull |
| An open door or a corner | The sound comes from there |
| A wall near the sound | The sound comes back from it |
| A closed place | It rings: long in a hall, short in a small room |
| A wall more than 17 meters away | An echo |
| Movement | A sound that comes closer is higher, and one that goes away is lower |

To say what a wall is made of, add a **Sound Surface** to its entity, or to a parent of many walls:

| Material | Absorbs | Lets Through |
| --- | --- | --- |
| Tiles, stone | 0.02 | 0.05 |
| Wood | 0.15 | 0.3 |
| Curtain, carpet | 0.6 | 0.8 |

To change how much of this a scene has, select **World Settings** and open **Sound**. There you turn all of it off, or change how loud rooms and echoes are.

### Decide yourself how a place rings

Add a **Sound Room** to an entity and give it a size. In this box, sounds ring as you say, and not as the walls say. Around the box, over the distance **Fade**, one becomes the other.

For water, add a **Muffle** to its **Effects**: all sounds are dull while the listener is in it.

### Change all sounds of a bus

In **World Settings > Sound > Buses**, add a bus and its effects:

| Effect | What it does |
| --- | --- |
| Echo | Says it again, softer each time |
| Reverb | Rings on, as in a hall |
| Muffle | Takes the high tones away |
| Radio | Sounds like a small speaker |

From code, call `SetBusEffects` of `SAudioSubsystem`.

### Make an effect of your own

Derive a struct from `FSoundEffect` in a header of your module. The build finds it, and it is in the list of effects:

```cpp
#include "Audio/Effects/Types/FSoundEffect.h"

// Makes a sound tremble
struct MSTRUCT(DisplayName("Tremble")) FTrembleEffect final : public FSoundEffect
{
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(20), Units("Hz"))
    float Speed = 6.0f;

    int32 GetMemorySize(float) const override { return 1; }
    void Process(const FSoundBlock& Block, TArrayView<float> Memory) const override;
};
```

```cpp
void FTrembleEffect::Process(const FSoundBlock& Block, TArrayView<float> Memory) const
{
    for (int32 Index = 0; Index < Block.Count; ++Index)
    {
        Memory[0] = LMathLibrary::Wrap(Memory[0] + Speed / Block.Rate, 1.0f);
        const float Volume = 0.75f + 0.25f * LMathLibrary::Sin(Memory[0] * 2.0f * LMathLibrary::Pi);
        Block.Left[Index] *= Volume;
        Block.Right[Index] *= Volume;
    }
}
```

`Process` runs on the thread of the sound. It must not wait, ask for memory or read the game. `Memory` holds what it has to remember.

### Play music

Load the sound in your game class and play it as a loop on the `Music` bus:

```cpp
#include "Assets/Registries/MAssetRegistry.h"

SAudioSubsystem& Audio = Application.GetSubsystem<SAudioSubsystem>();
const TResult<TSharedPtr<ASoundAsset>> Music = Audio.LoadSound(Application.GetSubsystem<MAssetRegistry>(), MusicId);
if (Music.IsOk())
{
    FSoundParams Params;
    Params.Volume = 0.6f;
    Params.bLoop = true;
    Params.Bus = "Music";
    MusicLoop = Audio.Play(Music.GetValue(), Params);
}
```

`MusicId` is an `FAssetId`, and `MusicLoop` is an `FSoundHandle` that you keep. Use the handle to change the music later:

```cpp
Audio.SetVolume(MusicLoop, 0.3f);
Audio.SetPaused(MusicLoop, true);
Audio.Stop(MusicLoop);
```

A handle stays safe after its sound ends. The calls then do nothing.

A worker decodes an `.ogg` file of more than 64 KB, so the game does not stop for it. The music starts as soon as it is decoded: about a third of a second later for a song of four minutes. The handle works in the meantime. To start the music without this delay, call `LoadSound` some seconds earlier and keep the result until you play it.

### Let the player change the volume

Each sound plays on a bus, which is a group with its own volume. The player can make the music quiet and keep the effects loud. To change a volume and save it for the next run:

```cpp
Application.SetUserSetting("audio.MusicVolume", "0.5");
```

This also works in a released game. See [From code](SettingsAndConsole.md#from-code).

| Bus | What plays on it |
| --- | --- |
| `Effects` | Everything, unless you choose another bus |
| `Music` | Sounds with **Bus** set to `Music` |
| `UI` | Sounds with **Bus** set to `UI` |
| A name of yours | Sounds with **Bus** set to that name. Set its volume with `SetBusVolume` |

### Stop the sounds in a menu

The sounds of the world hold while the game pauses, and continue when it goes on. `SetMuted(true)` of `SSoundPlayerSubsystem` stops them and prevents new ones.

While the window is minimized, the game runs no frames, and all sounds hold, also the music. They continue where they were when the window is back. Refer to [When the game goes away](Architecture.md#when-the-game-goes-away).

### Change a sound that plays

| Call | Meaning |
| --- | --- |
| `Seek(Handle, Seconds)` | Go to a moment of the sound |
| `SetPitch(Handle, Pitch)` | Play it faster and higher, or slower and lower |
| `SetLoop(Handle, bLoop)` | Repeat, or end after this time |
| `GetTime(Handle)` | Where it is now, in seconds |
| `SetBusMuted(Bus, bMuted)` | Silence a bus, and keep its volume |
| `SetMuted(bMuted)` | Silence everything, and keep the volumes |
| `GetPlaying()` | All sounds that play, for a tool |

These are functions of `SAudioSubsystem`.

## Reference

### Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `audio.Volume` | `1` | The volume of all sounds, from 0 to 1 |
| `audio.MusicVolume` | `1` | The volume of the `Music` bus |
| `audio.EffectsVolume` | `1` | The volume of the `Effects` bus |
| `audio.UIVolume` | `1` | The volume of the `UI` bus |
| `audio.Headphones` | `false` | For a player with headphones: each ear hears a sound at its own moment and in its own way |
| `audio.MostVoices` | `64` | How many sounds are heard at once. When more play, the loudest are heard |
| `audio.Rays` | `40` | How many lines a frame looks for walls with |

The audio module registers these settings as the struct `FAudioSettings`, in the `Audio` section. `SAudioSubsystem` reads them as it starts, so a saved volume applies from the first frame, and again after each change.

### Sound parameters

`SAudioSubsystem::Play` takes an `FSoundParams` with these values:

| Value | Default | Meaning |
| --- | --- | --- |
| `Volume` | `1` | From 0, silent, to 1, as recorded |
| `Pitch` | `1` | How fast, and so how high |
| `bLoop` | `false` | Repeat until you stop it |
| `Bus` | `"Effects"` | The group that sets its volume |
| `Place` | not set | Where it sounds in the world |
| `Reach` | 4 m to 40 m | How far it carries |

### File formats

| Format | Use it for |
| --- | --- |
| `.wav` | Short effects |
| `.ogg` (Vorbis) | Long sounds and music, because the files are smaller |

## Debug

### Hear one sound

Open the sound from the **Content Browser**. Its tab shows the wave.

| To | Do this |
| --- | --- |
| Play or stop | Click **Play**, or press `Space` |
| Go to a moment | Click or drag in the wave |
| Repeat it | Turn on **Loop** |

### Mix the sounds of the game

Open **Window > Debug > Audio Mixer**, then press **Play**. Each bus has a strip, and **Master** is for all of them.

| To | Do this |
| --- | --- |
| Change a volume | Drag the fader. The editor saves the setting in your project. |
| Go to full volume | Double-click the fader |
| Silence a bus | Click **Mute**. The editor does not save this. |
| Take everything back | Click **Reset All Volumes** |

The two bars of a strip show the left and the right speaker. Green is good, and red is too loud. The list on the right shows each sound that plays, with its bus, volume, distance and side.

### See the sounds

Type `show sounds` in the command bar, in a 2D or a 3D scene:

| Color | Meaning |
| --- | --- |
| Blue | How far a sound carries, and the boxes of Sound Rooms |
| Green | The way of a sound to the listener |
| Red | A sound that a wall muffles |
| Yellow | What a wall throws back |

### Log the sounds

Type `log.Level Verbose` in the command bar. The log then shows each sound that starts.

On a computer with no audio device, sounds are silent but start and end at the usual time. The game does not change.

## Limits

- A sound with a place becomes one of the listener's left and right. A stereo file plays there as mono.
- Walls count where they have a collider. A picture or a mesh without one lets every sound through.
- The engine loads the whole file into memory, also for music.
- When the application replaces the world, all sounds stop, also the music.

## Source

| Type | Responsibility |
| --- | --- |
| `SAudioSubsystem` | Loads and plays sounds through the audio device. It is a session subsystem |
| `SSoundPlayerSubsystem` | Plays the sounds of one world |
| `CSoundComponent` | A sound at an entity |
| `CSoundListenerComponent`, `CSoundRoomComponent`, `CSoundSurfaceComponent` | Who hears, how a place rings and what a wall does |
| `FSoundSettings` | What a scene does to its sounds |
| `FSoundEffect` | The base of all effects of a bus |
| `LAudioSpaceLibrary` | How loud a place is, and on which side |
| `ASoundAsset` | One sound in memory. A long `.ogg` file may still decode on a worker |
| `FSoundCue` | A sound and its volume, as a property |

The module is in `Engine/Source/Engine/Audio`.
