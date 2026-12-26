# Audio

The engine plays sound effects and music from `.wav` and `.ogg` files. A behavior plays sounds through `SSoundPlayerSubsystem`, which belongs to the world. For music and menus, use `SAudioSubsystem`, a subsystem of the session: `Application.GetSubsystem<SAudioSubsystem>()`. It runs after each frame's world, also when no world runs.

## Play a sound

### 1. Add the sound file

Put the file in the `Content` folder of your project, for example `Content/Sounds/Hit.wav`. The editor makes it an [asset](Assets.md).

### 2. Add a property

A sound cue is a sound with its volume. Add one to your behavior:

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

### Play a sound at a place

Give a position, and the sound becomes quieter with distance. It also moves to the left or right speaker. Both follow the sound and the camera while it plays.

```cpp
#include "World/Types/FScenePlane.h"

const FVector Location = GetEntity().ComputeWorldTransform().Location;
Sounds->Play(HitSound, FScenePlane::Of(GetWorld()).ToPlane(Location));
```

The position is a point on the 2D plane of the scene, and `ToPlane` calculates it. The player hears the sound from the position of the camera.

To change how far sounds carry:

```cpp
#include "Audio/Subsystems/SAudioSubsystem.h"

FAudioHearing Hearing;
Hearing.Near = 800.0f;
Hearing.Far = 4000.0f;
Hearing.PanWidth = 1600.0f;
Application.GetSubsystem<SAudioSubsystem>().SetHearing(Hearing);
```

A sound has full volume up to `Near` and is silent after `Far`. At `PanWidth` to one side, it plays from only one speaker. These values are the defaults, in centimeters.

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
| `Effects` | Everything from `SSoundPlayerSubsystem`, and the default for `SAudioSubsystem` |
| `Music` | Sounds that you play with `Bus` set to `"Music"` |
| `UI` | Sounds that you play with `Bus` set to `"UI"` |

### Stop the sounds in a menu

The sounds of the world hold while the game pauses, and continue when it goes on. `SetMuted(true)` of `SSoundPlayerSubsystem` stops them and prevents new ones.

While the window is minimized, the game runs no frames, and all sounds hold, also the music. They continue where they were when the window is back.

### Change a sound that plays

| Call | Meaning |
| --- | --- |
| `Seek(Handle, Seconds)` | Go to a moment of the sound |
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

The audio module registers these settings as the struct `FAudioSettings`, in the `Audio` section. `SAudioSubsystem` reads them as it starts, so a saved volume applies from the first frame, and again after each change.

### Sound parameters

`SAudioSubsystem::Play` takes an `FSoundParams` with these values:

| Value | Default | Meaning |
| --- | --- | --- |
| `Volume` | `1` | From 0, silent, to 1, as recorded |
| `bLoop` | `false` | Repeat until you stop it |
| `Bus` | `"Effects"` | The group that sets its volume |
| `Position` | not set | A place on the 2D plane of the scene |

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

### Log the sounds

Type `log.Level Verbose` in the command bar. The log then shows each sound that starts.

On a computer with no audio device, sounds are silent but start and end at the usual time. The game does not change.

## Limits

- Sound is 2D. In a 3D game, the height of a sound and the direction of the camera have no effect.
- `SSoundPlayerSubsystem` loops have no position. For a loop at a place, use `SAudioSubsystem::Play` with a position. Then call `SetPosition` when the object moves.
- The engine loads the whole file into memory, also for music.
- When the application replaces the world, all sounds stop, also the music.

## Source

| Type | Responsibility |
| --- | --- |
| `SAudioSubsystem` | Loads and plays sounds through the audio device. It is a session subsystem |
| `SSoundPlayerSubsystem` | Plays the sounds of one world |
| `ASoundAsset` | One sound in memory. A long `.ogg` file may still decode on a worker |
| `FSoundCue` | A sound and its volume, as a property |

The module is in `Engine/Source/Engine/Audio`.
