# Audio

The audio plays sounds: short ones that play once, such as a hit, and loops that play until they are stopped, such as an engine. Any number of sounds play at once, each at its own volume, and all of them at the master volume. [Guide 18](../Guides/18-PlayingSounds.md) adds sounds to a game step by step.

## Sounds

A sound is a `.wav` file in `Content`, an asset of the type `Sound` ([asset types](Assets.md#asset-types-eassettype)). Import it as any other asset; it gets a `.meta` file with its id. Plain 8-, 16- or 32-bit samples, mono or stereo, at any sample rate, all play: the audio converts them to the device's format as they play.

`Application.GetAssets().LoadSound(Id)` reads the file into an `MSound`: its samples, kept in memory, which any number of plays share. The asset manager loads each sound once, while something holds it, as it does textures. `Sound->GetDuration()` is its length in seconds.

Keep the loaded sounds a game needs, for example in its content struct, so they are ready when they play. Loading in the middle of a step would read a file from disk.

## Playing

```cpp
MAudio& Audio = Application.GetAudio();

// Once, at its own volume
Audio.Play(HitSound, {.Volume = 0.8f});

// In a loop, until it is stopped
const FSoundHandle Engine = Audio.Play(EngineSound, {.Volume = 0.5f, .bLoop = true});
Audio.SetVolume(Engine, 0.3f);
Audio.Stop(Engine);
```

| Call | Does |
| --- | --- |
| `Play(Sound, {.Volume, .bLoop})` | starts the sound and returns its `FSoundHandle`; an invalid handle when `Sound` is null |
| `Stop(Handle)`, `StopAll()` | stops one sound, or every sound, at once |
| `SetVolume(Handle, Volume)` | changes one sound's volume, from 0 to 1 |
| `IsPlaying(Handle)` | true while the sound plays; false once a sound that does not loop has played out |
| `SetMasterVolume(Volume)`, `GetMasterVolume()` | how loud every sound plays, on top of its own volume |
| `GetPlayingCount()`, `HasDevice()` | how many sounds play now; whether they reach an audio device |

A handle stays safe after its sound ends: `Stop` and `SetVolume` on it do nothing, and `IsPlaying` says false. So a loop that a game starts and stops, as Moon Miner's engine, can keep one handle and test it each step.

## In the application

- The application makes the `MAudio` at start, with the computer's default audio device, and calls its `Update` every frame. `Update` keeps the loops going and lets the sounds that played out go.
- The setting **`audio.Volume`** (0 to 1, default 1) is the master volume; Project Settings and the console change it while the game runs ([Settings](Settings.md#the-engines-settings)).
- When the application replaces its world, as the editor does when Play starts and stops, every sound stops. A game that stops in the editor never leaves a loop playing.
- **Without an audio device**, as on a server or in a test, the audio still starts sounds and ends them after their length, silently. A game behaves the same with or without speakers, and the log says once that sounds play silently. `SDL_AUDIO_DRIVER=dummy` asks for that silence on purpose, for automated runs on a computer that has speakers.

## In the editor

The Content Browser shows a sound's length when it is selected. **Double-click a sound**, or choose **Play Sound** in its menu, to hear it; another one stops the first.

## Where sounds come from in a game

Sounds are presentation, as sprites are: rules never play them. A game listens to what its rules did and plays the matching sound. Moon Miner does it in a `PostPhysics` behaviour, `MMoonMinerSounds`, that compares the run's state with the last step's. More ore means a blip, banked ore a chime, and a new hit flash a hit. Each contact that the [physics](Physics2D.md#contacts-and-sensors) reports between the ship and a rock or a wall is a bump, louder the faster the ship goes. The engine and laser loops follow the controls, and the title screen's demo run makes no sound.

## What comes next

Music streamed from longer files, sounds placed in the world that pan and fade with distance, and groups of sounds with their own volumes, such as effects and music.
