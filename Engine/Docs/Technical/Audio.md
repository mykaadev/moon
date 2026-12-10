# Audio

Behaviors play sounds through the world's **sound player**. A sound is an asset (`.wav` or `.ogg`), and a behavior names it with a **sound cue**: the sound and how loud it plays. Sounds can have a place in the world, so they pan left and right and fade with distance from the camera.

```
MShipController
├─ ThrustSound   Thrust.wav  · 0.45     a loop while the engine fires
└─ BumpSound     Bump.wav    · 0.8      once per bump, louder when faster
        │
        ▼
MSoundPlayer  (one per world, hears from the camera)  →  MAudio  →  speakers
```

## A sound cue

```cpp
/** A bump into a rock or a wall */
MPROPERTY(EditAnywhere, Category("Sounds"))
FSoundCue BumpSound{.Volume = 0.8f};
```

In Details, a cue shows a picker that offers only sound assets, and a volume from 0 to 1. The prefab or scene saves both, so sounds are chosen and balanced in the editor, not in code.

## Playing

Find the sound player in `OnSetup`, then play cues when things happen:

```cpp
void MShipController::OnSetup()
{
    Sounds = GetWorld().GetSubsystem<MSoundPlayer>();
}

void MShipController::OnTouchBegin(const FTouch2D& Touch)
{
    const float Speed = GetEntity().Get<FBody2DComponent>().Velocity.Length();
    Sounds->Play(BumpSound, Touch.Point, FMath::Clamp(Speed / 600.0f, 0.25f, 1.0f));
}
```

| Call | Does |
| --- | --- |
| `Play(Cue)` | plays it once, with no place, such as a menu click |
| `Play(Cue, Position, VolumeScale)` | plays it once at a 2D position on the scene's plane, at its volume times `VolumeScale` |
| `SetLooping(Handle, Cue, bOn)` | starts a loop while `bOn` is true and stops it when false; call it every step with the current state |
| `Stop(Handle)` | stops a sound |
| `SetMuted(bMuted)` | silences the world, such as on a title screen |

A loop that follows a state, such as an engine's rumble:

```cpp
Sounds->SetLooping(ThrustLoop, ThrustSound, bThrusting);   // ThrustLoop is an FSoundHandle member
```

Stop loops in `OnDisable` too, so a switched-off behavior goes quiet. A handle stays safe after its sound ends; calls on it then do nothing.

## Pausing and the world

The world's sounds hold when the game pauses and go on when it resumes, and they stop when the world ends, such as when Play stops in the editor. Each sound loads once, the first time it plays: `MAudio::LoadSound` reads it from the asset registry and keeps it, and drops it when the registry reports its file changed.

## Distance

A placed sound plays at full volume within 8 m of the camera, fades to silence at 40 m, and pans fully to one side 16 m to the left or right. The listener is the camera the world is seen through: the active camera with the highest priority, on an active entity.

## Volume settings

Every sound plays on a **bus**: `Effects` for the sound player's cues, plus `Music` and `UI`. The player can set each in the game's settings:

| Setting | Changes |
| --- | --- |
| `audio.Volume` | every sound |
| `audio.EffectsVolume`, `audio.MusicVolume`, `audio.UIVolume` | one bus |

All are from 0 (silent) to 1. For music or a sound outside any world, play it on the application's audio directly: `Application.GetAudio().Play(Sound, {.Volume = 0.5f, .bLoop = true, .Bus = "Music"})`.

## Trying a sound

Open a sound from the editor's Content Browser (double-click or Enter) and press **Play** in the Asset Viewer to hear it.

## How it works inside

### From a cue to the speakers

```
behavior   Sounds->Play(BumpSound, Touch.Point)
   │
MSoundPlayer    the world's: the sound found or loaded (once per world), the handle kept
   │            Late group: the listener moved to the camera, finished handles dropped
MAudio          the application's: one voice per playing sound, each with its own stream
   │            after the world's update: loops refilled, loudness of placed sounds followed
device          mixes the streams
```

An `MSound` is the whole file decoded into memory: a `.wav` as it is, an `.ogg` decoded at once into 16-bit samples. Any number of voices can share one sound. When a sound starts, `MAudio::Play` makes an audio stream that converts the sound's format into the device's. It queues the samples on the stream and hands the stream to the device, which mixes every stream. A loop starts with two copies queued, so it never runs dry between two frames.

A voice's loudness is its volume × its bus's volume × the master volume × its distance factor, set as the stream's gain. Changing the master or a bus volume sets every stream's gain at once.

`MAudio::Update` runs every frame after the world's update, with the frame's real time. For each voice that is not paused:

- a loop with less than one copy left queued gets another copy;
- a placed sound's gain follows the listener;
- a sound that played out is freed.

With no audio device there are no streams. A voice then ends when its time passes its length, so a game behaves the same without sound.

### Placed sounds

`MSoundPlayer` moves the listener, each frame in the `Late` group, to the active camera with the highest priority, on the scene's plane. A placed sound gets a loudness from its distance and a side from how far it is to the left or right:

```
distance   0 m ──── 8 m ─────────────────── 40 m
loudness   full     fades, gently near the end   silent

side      −16 m ──────── 0 m ──────── +16 m
          left only    both alike    right only
```

The two speakers keep the same total loudness as the sound crosses from side to side. The side is applied once, to a 32-bit stereo copy of the samples made when the sound starts. A loop makes it again at each repeat, from where the sound is then. So a placed loop's loudness follows it every frame, while its side changes only when it repeats.

### A world's sounds

Every game world makes a sound player; an editor's Edit world does not. It keeps the handles it started. Pausing the world takes their streams off the device, which keeps what they had queued until they go back on. `SetMuted(true)` stops them and plays nothing new. When the world ends, the player's destructor stops every one, so no sound outlives Play in the editor. Each sound asset loads the first time a cue names it, and the player keeps it for the world's life. A sound that fails to load is remembered as missing, with one warning.

| Sounds decoded once, mixed by the device | |
| --- | --- |
| What it buys | playing a sound reads no file and decodes nothing; copies of one sound share its samples; the device does the mixing, off the game's thread |
| The catch | each sound sits decoded in memory (a minute of 16-bit stereo at 44.1 kHz is about 10 MB), so long music costs memory; a placed sound copies and converts its samples when it starts and at each repeat of a loop |
| How to see it | a `-Benchmark` run reports the most sounds playing at once (`MostSounds`); each start is logged in the `Audio` category at Verbose level; no Insights counter |

## Next

[Guide 7](../Guides/07-MakingThingsCollide.md) makes things touch; a touch is a good moment for a sound.
