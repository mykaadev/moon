# Audio

The audio plays sounds: short ones that play once, such as a hit, and loops that play until they are stopped, such as an engine. Any number of sounds play at once, each at its own volume, and all of them at the master volume. [Guide 18](../Guides/18-PlayingSounds.md) adds sounds to a game step by step.

## How it works

```
LoadSound(Id) ──▶ MSound: every sample decoded, in memory, shared by every play
Play(Sound)   ──▶ a voice: the sound's samples, panned by its place, queued on a stream of
                  its own, at its volume × its bus's × the master volume × its distance
the audio device's thread ──▶ mixes every voice's stream ──▶ speakers
Update, each frame ──▶ queues a loop again, lets voices that played out go
```

The game's thread only starts, changes and stops voices; the mixing happens on the audio device's own thread, so a slow frame never makes the sound stutter.

| Gives | Because |
| --- | --- |
| **Instant, cheap plays** | a sound's samples are in memory before it plays, so starting it reads nothing from disk, and a hundred plays of one hit share one copy |
| **No stutter from slow frames** | the device mixes on its own thread from what is already queued |
| **The same game without speakers** | without a device, voices still start and end on time, silently, so tests and servers run the same rules |

| Costs | So |
| --- | --- |
| **Memory for every loaded sound** | an Ogg file decodes whole when it loads: small on disk, as large as a WAV in memory. Long music waits for streaming |
| **A placed sound keeps its side** | its left and right are worked into its queued samples when it starts, so a sound that moves changes side only when its loop repeats; its distance, which sets its volume, follows it all the time |
| **One voice per play** | each play is a stream; thousands at once would cost thousands of streams. Play the sounds a player can hear apart |

## Sounds

A sound is a `.wav` or an `.ogg` file in `Content`, an asset of the type `Sound` ([asset types](Assets.md#asset-types-eassettype)). Import it as any other asset; it gets a `.meta` file with its id. WAV files with plain 8-, 16- or 32-bit samples, and Ogg Vorbis files, mono or stereo, at any sample rate, all play: the audio converts them to the device's format as they play. An Ogg file is a tenth of a WAV's size; it decodes whole when it loads, with [stb_vorbis](Licenses.md), so it costs the same memory as a WAV once loaded.

`Application.GetAssets().LoadSound(Id)` reads the file into an `MSound`: its samples, kept in memory, which any number of plays share. The asset manager loads each sound once, while something holds it, as it does textures. `Sound->GetDuration()` is its length in seconds, and `Sound->GetPeaks(Count)` its loudness in Count parts, from 0 to 1, as a waveform shows it.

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
| `Play(Sound, {.Volume, .bLoop, .Bus, .Position})` | starts the sound and returns its `FSoundHandle`; an invalid handle when `Sound` is null |
| `Stop(Handle)`, `StopAll()` | stops one sound, or every sound, at once |
| `SetVolume(Handle, Volume)` | changes one sound's volume, from 0 to 1 |
| `IsPlaying(Handle)` | true while the sound plays; false once a sound that does not loop has played out |
| `SetMasterVolume(Volume)`, `GetMasterVolume()` | how loud every sound plays, on top of its own volume |
| `SetBusVolume(Bus, Volume)`, `GetBusVolume(Bus)` | how loud the sounds of a bus play, on top of their own volume and under the master volume |
| `SetListener(Position)`, `SetHearing({.Near, .Far, .PanWidth})`, `SetPosition(Handle, Position)` | where placed sounds are heard from; how far they carry; moving a placed sound |
| `GetPlayingCount()`, `HasDevice()` | how many sounds play now; whether they reach an audio device |

A handle stays safe after its sound ends: `Stop` and `SetVolume` on it do nothing, and `IsPlaying` says false. So a loop that a game starts and stops, as Moon Miner's engine, can keep one handle and test it each step.

## Buses

Each sound plays on a bus, a name that groups sounds under one volume: `Effects` by default, or `.Bus = "Music"` or `.Bus = "UI"`, or any name a game chooses. A sound's loudness is its own volume, times its bus's, times the master volume. The standard buses, `MAudio::StandardBuses`, have settings: **`audio.MusicVolume`**, **`audio.EffectsVolume`** and **`audio.UIVolume`**, 0 to 1, default 1.

## Sounds in the world

A sound with a `.Position`, in centimeters on the scene's plane, is heard from the listener that `SetListener` places, such as at the camera or the player:

- It plays at full volume within `Near` (8 m), fades to silence at `Far` (40 m), and follows the listener's distance while it plays.
- It pans to its side, fully to one speaker `PanWidth` (16 m) to the left or right, keeping its loudness as it moves (equal power). The side is set when it starts, and again each time a loop repeats.

`FAudioSpace` holds the arithmetic: `GetAttenuation`, `GetPan` and `GetSpeakerGains`. Sounds without a position, such as music and clicks, play from the middle at full volume.

## In the application

- The application makes the `MAudio` at start, with the computer's default audio device, and calls its `Update` every frame. `Update` keeps the loops going and lets the sounds that played out go.
- The setting **`audio.Volume`** (0 to 1, default 1) is the master volume, and the three bus settings the buses' volumes; Project Settings and the console change them while the game runs ([Settings](Settings.md#the-engines-settings)).
- When the application replaces its world, as the editor does when Play starts and stops, every sound stops. A game that stops in the editor never leaves a loop playing.
- **Without an audio device**, as on a server or in a test, the audio still starts sounds and ends them after their length, silently. A game behaves the same with or without speakers, and the log says once that sounds play silently. `SDL_AUDIO_DRIVER=dummy` asks for that silence on purpose, for automated runs on a computer that has speakers.

## In the editor

The Content Browser shows a sound's length when it is selected. **Double-click a sound**, or choose **Play Sound** in its menu, to hear it; another one stops the first.

## Where sounds come from in a game

Sounds are presentation, as sprites are: rules never play them. A game listens to what its rules did and plays the matching sound. Moon Miner does it in a `PostPhysics` scene subsystem, `MMoonMinerSounds`, that compares the run's state with the last step's. More ore means a blip from the rock being mined, banked ore a chime, and a new hit flash a hit. Each contact that the [physics](Physics2D.md#contacts-and-sensors) reports between the ship and a rock or a wall is a bump, at the contact point, louder the faster the ship goes. The ship is the listener, so the blips and bumps come from their side. The engine and laser loops follow the controls, the start and game-over sounds (the second an Ogg file) play on the `UI` bus, and the title screen's demo run makes no sound.

## What comes next

Music streamed from longer files instead of decoded whole; the SoundEditor board's editor; effects on buses, such as a low-pass filter for being under water; sounds in 3D scenes.
