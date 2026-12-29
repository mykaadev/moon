# Playing a sound

<!-- route {"id": "sound", "family": "game"} -->

*From Play to the speakers.*

Play returns at once with a number. Behind it, the engine finds the samples, asks the scene how the sound comes to the listener, and mixes it with all the others.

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

<!-- stop {"id": "sound-start", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SSoundPlayerSubsystem.cpp", "from": "FSoundHandle SSoundPlayerSubsystem::Start(", "to": null, "mark": ["FindSound", "Audio->Play", "Playing.Emplace"], "checked": "bf23adf4701d"} -->

Behaviors play their sounds through a subsystem of the world. It remembers what it started, so it can hold the sounds when the game holds, and stop them when the world ends. The audio itself belongs to the program and plays for all worlds.

If a sound is missing, you get an invalid handle, and the game goes on. The log warns one time for the file, not one time for each shot.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SSoundPlayerSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SSoundPlayerSubsystem.cpp)

## One copy of each sound

<!-- stop {"id": "sound-load", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "SAudioSubsystem::LoadSound(", "to": null, "mark": ["Cached->Pin()", "ASoundAsset::Load", "Sounds.Find(Assets, Id)"], "checked": "fa433a2825f3"} -->

Many entities can play the same sound at the same time, and all use the same samples. The audio only knows the sounds that somebody still holds. The player of each world holds those that it played, so a short effect is read from the disk one time for a world. This happens at the first Play. A sound whose file changed is read again when it next plays.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## Long files decode on a worker

<!-- stop {"id": "sound-decode", "file": "Engine/Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp", "from": "TResult<TUniquePtr<ASoundAsset>> ASoundAsset::LoadOgg(", "to": null, "mark": ["LongFileBytes", "Jobs->Start", "return Sound;"], "checked": "b2af0f0a00b7"} -->

A .wav file needs little work, but an .ogg file must be decoded. For a file of music this would stop the game for a moment. So a long file only gives its format and its length here, and a worker decodes the rest.

The sound counts as playing from the start, but it is silent until the samples are there. Then it starts at its beginning.

[`Engine/Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp`](../../Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp)

## The way through the scene

<!-- stop {"id": "sound-space", "file": "Engine/Source/Engine/Audio/Private/Audio/Space/Objects/MSoundSpace.cpp", "from": "void MSoundSpace::LookAt(FSound& Sound)", "to": null, "mark": ["Find(Ears, From", "Find(From, Ears", "FindCorner", "FindBounces"], "checked": "81563e7e46ff"} -->

A sound with a place is not only near or far. This function sends a few lines through the scene and asks what they meet. One goes straight from the ears to the sound, and some go beside it. When all are free, one hears the sound as it is. When a wall is in the way, a line from the other side finds its back, so its thickness is known, and what its surface lets through.

A blocked sound then looks for a corner: a place that both the listener and the sound can see, such as an open door. From there it is heard, with the length of the whole way.

The lines only ask the world what is solid. They do not know whether 2D or 3D physics answers, so all this is the same in a 2D game. A frame has a fixed number of lines, and the sounds take turns.

[`Engine/Source/Engine/Audio/Private/Audio/Space/Objects/MSoundSpace.cpp`](../../Source/Engine/Audio/Private/Audio/Space/Objects/MSoundSpace.cpp)

## The ring of a room

<!-- stop {"id": "sound-room", "file": "Engine/Source/Engine/Audio/Private/Audio/Space/Objects/MSoundSpace.cpp", "from": "void MSoundSpace::Understand(float DeltaTime)", "to": null, "mark": ["Inside +=", "Wall += Area", "Decay =", "Room.Echoes.Add"], "checked": "154eb22eeb6d"} -->

Other lines go from the listener to all sides. Each stands for a slice of the place around it. Together they tell how large it is and how much wall it has. From this and from what the walls swallow follows how long a sound rings, with the formula that also architects use.

A place with an opening rings less, because nothing comes back from there. A wall that is far away and faces the listener gives an echo of its own.

[`Engine/Source/Engine/Audio/Private/Audio/Space/Objects/MSoundSpace.cpp`](../../Source/Engine/Audio/Private/Audio/Space/Objects/MSoundSpace.cpp)

## How loud, and how high

<!-- stop {"id": "sound-gain", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "void SAudioSubsystem::Hear(", "to": null, "mark": ["MasterVolume", "GetAttenuation", "Voice.Doppler"], "checked": "aee44e533cad"} -->

The volume is a product: the sound, its bus, such as Music or Effects, the volume of the program, the distance, and what the walls leave of it.

The function also compares how long the way was a frame ago. A sound that comes closer pushes its waves together, so it is higher. One that jumps, as through a portal, is no fast car, so its tone stays.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## Left or right

<!-- stop {"id": "sound-side", "file": "Engine/Source/Engine/Audio/Private/Audio/Libraries/LAudioSpaceLibrary.cpp", "from": "void LAudioSpaceLibrary::GetEars(", "to": null, "mark": ["bHeadphones", "Angle", "LongestEarDelay"], "checked": "1c3480abbcac"} -->

Two speakers share a sound: both volumes together are as loud on each side as in the middle. With headphones, each ear hears on its own. The far ear hears the sound a moment later and duller, because the head is in between. This tells one from where a sound comes.

What comes from behind is a little duller too. In a 2D scene, the ears are in front of the picture, so nothing is behind them.

[`Engine/Source/Engine/Audio/Private/Audio/Libraries/LAudioSpaceLibrary.cpp`](../../Source/Engine/Audio/Private/Audio/Libraries/LAudioSpaceLibrary.cpp)

## The loudest get a place

<!-- stop {"id": "sound-voice", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "void SAudioSubsystem::SharePlaces()", "to": null, "mark": ["Softest", "Wishes.Sort", "KeepShare", "Mixer->IsFree"], "checked": "15f7d72800cc"} -->

The mixer has a fixed number of places. When more sounds play, the loudest at the ears get them. The others go on by the clock, and come back softly when they are loud enough. So a thousand sounds cost no more than those that one can hear.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## Once in each frame

<!-- stop {"id": "sound-update", "file": "Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp", "from": "void SAudioSubsystem::Update(", "to": null, "mark": ["IsDecoded", "GetProgress", "Hear(Voice", "Show()"], "checked": "8d1689ff57d7"} -->

After the world, the audio looks at each voice. It starts one whose samples have arrived, asks the mixer how far the others are, and lets go of what has ended. Then it writes down how each sound should be heard from now on.

From then on the handle of a sound that ended names nothing. You can still call Stop or SetVolume with it, and nothing happens.

If the computer has no audio device, there is no mixer. The sounds still count their time and end, so the game behaves the same.

[`Engine/Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp`](../../Source/Engine/Audio/Private/Audio/Subsystems/SAudioSubsystem.cpp)

## The thread of the sound

<!-- stop {"id": "sound-mix", "file": "Engine/Source/Engine/Audio/Private/Audio/Mixer/Objects/MSoundMixer.cpp", "from": "void MSoundMixer::Mix(", "to": null, "mark": ["NewBit", "MixVoice", "Process", "MixRoom"], "checked": "85e78561693d"} -->

The device asks for samples on a thread of its own. This function makes them. It reads each sound at its own speed, adds what comes straight to each ear and what comes back from the walls, lets each bus go through its effects, and adds the ring of the room.

The game and this thread never wait for each other. There are three notes that say what to play: the game writes one, the mixer reads one, and the third lies between them. They exchange them with one step that cannot be interrupted. The audio thread must never be late, or you hear a crack, so it asks for no memory either.

[`Engine/Source/Engine/Audio/Private/Audio/Mixer/Objects/MSoundMixer.cpp`](../../Source/Engine/Audio/Private/Audio/Mixer/Objects/MSoundMixer.cpp)

## A sound of your own

<!-- stop {"id": "sound-own", "file": "Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.h", "from": "class BCoinBehavior final", "to": null, "mark": ["MPROPERTY(EditAnywhere)", "FSoundCue Sound"], "checked": "191dc8c99f0d"} -->

Put a .wav or .ogg file in the Content folder of your project, and the editor makes it an asset. Add `"Audio"` to the Dependencies of your module, and give your behavior an FSoundCue with MPROPERTY, as the coin of the Playground has. The cue is a sound and how it plays, and you select both in the Details panel.

To hear it, find the player with `GetWorld().FindSubsystem<SSoundPlayerSubsystem>()` and call Play with the cue. Give Play a place as well, and the sound comes from there. PlayAt follows an entity. Without code, a Sound component does the same. [Audio](../Technical/Audio.md#play-a-sound) shows each step.

[`Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.h`](../../../Projects/Playground/Source/Playground/Private/Playground/Round/Behaviors/BCoinBehavior.h)

## Changing it while it plays

<!-- stop {"id": "sound-own-loop", "file": "Projects/Playground/Source/Playground/Private/Playground/Seats/Behaviors/BSeatBehavior.cpp", "from": "void BSeatBehavior::OnUpdate(", "to": 10, "mark": ["SetLooping(EngineLoop"], "checked": "74d9d2279708"} -->

The rides of the Playground have an engine that sounds while somebody drives. The behavior keeps a handle, and calls SetLooping in each update with the answer to one question: is it on? The loop starts and stops when the answer changes. Stop it in OnDisable too, because the sound does not belong to the entity.

For more, take the handle to the SAudioSubsystem subsystem. SetVolume, SetPitch, Seek and Stop work on a sound that plays. [Audio](../Technical/Audio.md#change-a-sound-that-plays) shows the calls.

[`Projects/Playground/Source/Playground/Private/Playground/Seats/Behaviors/BSeatBehavior.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Seats/Behaviors/BSeatBehavior.cpp)
