# Playing a sound

<!-- route {"id": "sound", "family": "game"} -->

*From Play to the speakers.*

Play returns at once with a number. Behind it, the engine finds the samples, gives them a stream of their own, and changes the volume and the side as things move.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## The world plays a sound

<!-- stop {"id": "sound-start", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SSoundPlayerSubsystem.cpp", "from": "FSoundHandle SSoundPlayerSubsystem::Start(", "to": null, "mark": ["FindSound", "Audio->Play", "Playing.Add"], "checked": "06383649c9cf"} -->

Behaviors play their sounds through a subsystem of the world. It remembers what it started, so it can hold the sounds when the game holds, and stop them when the world ends. The audio itself belongs to the program and plays for all worlds.

If a sound is missing, you get an invalid handle, and the game goes on. The log warns one time for the file, not one time for each shot.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SSoundPlayerSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SSoundPlayerSubsystem.cpp)

## One copy of each sound

<!-- stop {"id": "sound-load", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "SAudioSubsystem::LoadSound(", "to": null, "mark": ["Cached->Pin()", "ASoundAsset::Load", "Sounds.Find(Assets, Id)"], "checked": "fa433a2825f3"} -->

Many entities can play the same sound at the same time, and all use the same samples. The audio only knows the sounds that somebody still holds. The player of each world holds those that it played, so a short effect is read from the disk one time for a world. This happens at the first Play. A sound whose file changed is read again when it next plays.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## Long files decode on a worker

<!-- stop {"id": "sound-decode", "file": "Engine/Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp", "from": "TResult<TUniquePtr<ASoundAsset>> ASoundAsset::LoadOgg(", "to": null, "mark": ["LongFileBytes", "Jobs->Start", "return Sound;"], "checked": "a809efcdb133"} -->

A .wav file needs little work, but an .ogg file must be decoded. For a file of music this would stop the game for a moment. So a long file only gives its format and its length here, and a worker decodes the rest.

The sound counts as playing from the start, but it is silent until the samples are there. Then it starts at its beginning.

[`Engine/Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp`](../../Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp)

## A stream for each voice

<!-- stop {"id": "sound-voice", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "bool SAudioSubsystem::StartVoice(", "to": null, "mark": ["SDL_CreateAudioStream", "MPannedStream::Create", "ApplyGain", "SDL_BindAudioStream"], "checked": "6ec1d6ce2c57"} -->

Each sound that plays is a voice with a stream of the SDL library. The stream converts the samples to the format of the device. SDL mixes all streams together on the audio thread, which is a different thread from the game. The stream gets the whole sound before it goes to the device, and a loop gets two copies. A slow frame thus does not cut a sound that plays.

If the computer has no audio device, a voice has no stream. It still counts its time and ends, so the game behaves the same.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## How loud

<!-- stop {"id": "sound-gain", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "float SAudioSubsystem::GetGain(", "to": null, "mark": ["GetAttenuation", "GetBusVolume"], "checked": "881f1c7b502f"} -->

The volume is a product: the sound, its bus, such as Music or Effects, the volume of the program, and the distance. A sound with a place is at its full volume near the listener and fades to nothing farther away. The world puts the listener at its camera.

Places are points on the flat plane of the scene, which is the ground unless the scene is a side view. So the height of a sound over the ground does not count, and neither does the direction in which the camera looks.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## Left or right

<!-- stop {"id": "sound-side", "file": "Engine/Source/Engine/Audio/Private/Audio/Objects/MPannedStream.cpp", "from": "MPannedStream::TakeSamples(", "to": null, "mark": ["GetSpeakerGains(Panned.Pan", "MaxFrames = 512", "*= Left"], "checked": "713c1f2a51a1"} -->

SDL calls this on the audio thread when the device needs samples of a sound with a place. It sets how much each speaker gets. The game only writes one number, the side, and this function reads it at the last moment. A sound thus changes sides while it plays, and samples that wait do not keep an old side.

The audio thread must never be late, or you hear a crack. So the function works in a small buffer on its stack and asks for no memory of its own.

[`Engine/Source/Engine/Audio/Private/Audio/Objects/MPannedStream.cpp`](../../Source/Engine/Audio/Private/Audio/Objects/MPannedStream.cpp)

## Once in each frame

<!-- stop {"id": "sound-update", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "void SAudioSubsystem::Update(", "to": null, "mark": ["!Voice.bStarted && !StartVoice", "QueueSamples", "ApplyGain", "Release(Voice)"], "checked": "bfc333387867"} -->

After the world, the audio looks at each voice. It starts one whose samples have arrived. It gives a loop another copy of its samples when less than one copy is left, so there is no gap between two rounds. Only a frame that is longer than the whole loop could leave one. To ask how much is left makes the thread of the device wait, so the audio asks only when it can be too little. It follows the listener, and lets go of what has ended.

From then on the handle names nothing. You can still call Stop or SetVolume with it, and nothing happens.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## A sound of your own

<!-- stop {"id": "sound-own", "file": "Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.h", "from": "class BCoinBehavior final", "to": null, "mark": ["MPROPERTY(EditAnywhere)", "FSoundCue Sound"], "checked": "191dc8c99f0d"} -->

Put a .wav or .ogg file in the Content folder of your project, and the editor makes it an asset. Add `"Audio"` to the Dependencies of your module, and give your behavior an FSoundCue with MPROPERTY, as the coin of the Playground has. The cue is a sound and its volume, and you select both in the Details panel.

To hear it, find the player with `GetWorld().FindSubsystem<SSoundPlayerSubsystem>()` and call Play with the cue. Give Play a point on the plane of the scene as well, and the sound comes from there. [Audio](../Technical/Audio.md#play-a-sound) shows each step.

[`Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.h`](../../../Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.h)

## Changing it while it plays

<!-- stop {"id": "sound-own-loop", "file": "Projects/Playground/Source/Playground/Private/Playground/Seats/Behaviors/BSeatBehavior.cpp", "from": "void BSeatBehavior::OnUpdate(", "to": 10, "mark": ["SetLooping(EngineLoop"], "checked": "74d9d2279708"} -->

The rides of the Playground have an engine that sounds while somebody drives. The behavior keeps a handle, and calls SetLooping in each update with the answer to one question: is it on? The loop starts and stops when the answer changes. Stop it in OnDisable too, because the sound does not belong to the entity.

For more, take the handle to the SAudioSubsystem subsystem. SetVolume, SetPosition, Seek and Stop work on a sound that plays. SetPosition needs a sound that started with a place. [Audio](../Technical/Audio.md#change-a-sound-that-plays) shows the calls.

[`Projects/Playground/Source/Playground/Private/Playground/Seats/Behaviors/BSeatBehavior.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Seats/Behaviors/BSeatBehavior.cpp)
