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

A placed sound plays at full volume within 8 m of the camera, fades to silence at 40 m, and pans fully to one side 16 m to the left or right. The listener is the active camera with the highest priority.

## Volume settings

Every sound plays on a **bus**: `Effects` for the sound player's cues, plus `Music` and `UI`. The player can set each in the game's settings:

| Setting | Changes |
| --- | --- |
| `audio.Volume` | every sound |
| `audio.EffectsVolume`, `audio.MusicVolume`, `audio.UIVolume` | one bus |

All are from 0 (silent) to 1. For music or a sound outside any world, play it on the application's audio directly: `Application.GetAudio().Play(Sound, {.Volume = 0.5f, .bLoop = true, .Bus = "Music"})`.

## Trying a sound

Double-click a sound in the editor's Content Browser to hear it, or pick **Play Sound** from its menu.

## Next

[Guide 7](../Guides/07-MakingThingsCollide.md) makes things touch; a touch is a good moment for a sound.
