# Tracing a frame

<!-- route {"id": "trace", "family": "editor"} -->

*From a line of code to a bar in Insights.*

A zone is one line at the start of a block, and Insights shows it as a bar. Zones are cheap enough to stay in the code of each build that is not for players. They come from each thread and from the GPU, and lie on one clock.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## A new frame

<!-- stop {"id": "trace-frame", "file": "Engine/Source/Engine/Core/Private/Core/Profiling/Libraries/LTraceLibrary.cpp", "from": "void LTraceLibrary::BeginFrame()", "to": null, "mark": ["Frames.RemoveAt(0);", "Frames.Add(MoveTemp(Current));", "Current.StartNanoseconds = Time;"], "checked": "1f369785b616"} -->

The first line of RunFrame closes the last frame and opens the next one. The newest 600 frames stay in memory, and the oldest one goes. So nobody has to start a recording before a hitch: when you see one, its frame is still there.

Log lines go into the frame too. Those from before the first frame, such as from the start of the program, go into the first one.

[`Engine/Source/Engine/Core/Private/Core/Profiling/Libraries/LTraceLibrary.cpp`](../../Source/Engine/Core/Private/Core/Profiling/Libraries/LTraceLibrary.cpp)

## One line in the code

<!-- stop {"id": "trace-scope", "file": "Engine/Source/Engine/Core/Public/Core/Profiling/Objects/MTraceScope.h", "from": "class MTraceScope final", "to": 22, "mark": ["LTraceLibrary::BeginZone(Name)", "LTraceLibrary::EndZone()", "#if ENGINE_BUILD_SHIPPING", "(Name \"\")"], "checked": "a38450722efc"} -->

The line makes an object that begins the zone. The compiler destroys the object at the end of the block, also after an early return, and that ends the zone. In a Shipping build the line is empty.

The two quotes after Name are a trick. Next to a text in quotes they change nothing, but next to a variable they do not compile. So a name is always text that lives as long as the program. ENGINE_TRACE_SCOPE_TEXT is for a name that is made while the program runs, such as the id of a panel. KeepName keeps one copy of each such name.

[`Engine/Source/Engine/Core/Public/Core/Profiling/Objects/MTraceScope.h`](../../Source/Engine/Core/Public/Core/Profiling/Objects/MTraceScope.h)

## Recording a zone

<!-- stop {"id": "trace-record", "file": "Engine/Source/Engine/Core/Private/Core/Profiling/Libraries/LTraceLibrary.cpp", "from": "void LTraceLibrary::BeginZone(", "to": "    Current.Zones.Add(Zone);", "mark": ["OpenNames[OpenCount]", "OpenStarts[OpenCount] = Now();", "const MScopeLock Lock(Mutex);"], "checked": "dd3b2e0d25cc"} -->

The zones that are open belong to the thread, so to begin one takes no lock. Only a finished zone goes into the shared frame, under a lock that is held for one Add. The name is never copied: the zone keeps the pointer.

The number of open zones is the depth of the bar. A zone lands in the frame in which it ends, also when a worker began it in the frame before.

[`Engine/Source/Engine/Core/Private/Core/Profiling/Libraries/LTraceLibrary.cpp`](../../Source/Engine/Core/Private/Core/Profiling/Libraries/LTraceLibrary.cpp)

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## The time on the GPU

<!-- stop {"id": "trace-gpu", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp", "from": "void MVulkanFrames::TraceTimes(", "to": null, "mark": ["vkGetQueryPoolResults(", "Device.GetTraceOffset(ReferenceTicks)", "Device.GetTimestampPeriod()", "LTraceLibrary::AddGpuZone("], "checked": "4fce4db90ba8"} -->

The GPU works on a frame after the CPU has gone on, so its times are not there yet. The renderer reads them when the GPU is done with the frame, and AddGpuZone puts them back into the frame that sent the work.

The GPU counts in ticks of its own. If the driver can read both clocks at one moment, the ticks are matched to the clock of the CPU. If not, the start of the frame on the GPU is set to the time when it was sent.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp)

## Saving the frames

<!-- stop {"id": "trace-save", "file": "Engine/Source/Engine/Core/Private/Core/Profiling/Objects/MTraceRecording.cpp", "from": "TArray<uint8> MTraceRecording::Write() const", "to": "            LTraceFileBytesLibrary::Put<int32>(Bytes, Zone.Thread);", "mark": ["LTraceFileBytesLibrary::PutText(Bytes, *Name);", "Frame.Zones", "IndexOf(Zone.Name)"], "checked": "1d811300ca41"} -->

The same few names occur in each frame. The file has a list of them at the start, and each zone holds only the number of its name. So a file with many frames stays small.

A pointer to a name means nothing in another program. A recording therefore has its own copy of each name, and a frame that is read from a file points at those.

[`Engine/Source/Engine/Core/Private/Core/Profiling/Objects/MTraceRecording.cpp`](../../Source/Engine/Core/Private/Core/Profiling/Objects/MTraceRecording.cpp)

## Watching from outside

<!-- stop {"id": "trace-publish", "file": "Engine/Source/Engine/Application/Private/Developer/Application/Insights/Libraries/LInsightsLinkLibrary.cpp", "from": "void LInsightsLinkLibrary::Publish(", "to": null, "mark": ["LTraceLibrary::ReadFrames(", "Jobs.Start(1, 1,", "LFileSystemLibrary::Replace(Temporary, LivePath)"], "checked": "62ed816d79ab"} -->

Insights can also be a program of its own. The two programs talk through files in one folder. While Insights is open, it keeps rewriting a small file there, and each other program of the engine that runs then writes its last frames beside it.

A worker writes them under another name first, then swaps the file in, so Insights never reads half of one. When nobody listens, the program deletes its file and writes nothing.

[`Engine/Source/Engine/Application/Private/Developer/Application/Insights/Libraries/LInsightsLinkLibrary.cpp`](../../Source/Engine/Application/Private/Developer/Application/Insights/Libraries/LInsightsLinkLibrary.cpp)

## Drawing the bars

<!-- stop {"id": "trace-bar", "file": "Engine/Source/Engine/Application/Private/Developer/Application/Insights/Widgets/WInsightsFramesWidget.cpp", "from": "int32 WInsightsFramesWidget::DrawZones(", "to": "        Canvas.FillRect(Min, Max", "mark": ["ToX(Zone.StartNanoseconds)", "Lane.Thread == Zone.Thread", "static_cast<float>(Zone.Depth)", "X0 + 1.0f", "LInsightsStatsLibrary::GetZoneColor("], "checked": "76e3a5b1234d"} -->

Now a zone is a rectangle: the thread gives the lane, the depth gives the row, and the time gives the left and right side. A very short zone is still one pixel wide, so it does not vanish.

The color comes from the name, so the same work has the same color in each frame and in each trace.

[`Engine/Source/Engine/Application/Private/Developer/Application/Insights/Widgets/WInsightsFramesWidget.cpp`](../../Source/Engine/Application/Private/Developer/Application/Insights/Widgets/WInsightsFramesWidget.cpp)

## Your own zone and counter

<!-- stop {"id": "trace-own", "file": "Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp", "from": "void SPhysics3DSubsystem::StepPhysicsWorld(", "to": null, "mark": ["ENGINE_TRACE_SCOPE(\"Physics3D.Step\");", "LTraceLibrary::AddParts(Start, Parts);", "ENGINE_TRACE_COUNTER("], "checked": "e1230d03317b"} -->

The physics times its step and counts the bodies that are awake. Together they tell you whether a slow frame had more work, or did the same work slower. The step runs in a library that has no zones but times its parts itself, and AddParts puts those times inside the zone.

Do the same in your code. Put ENGINE_TRACE_SCOPE at the start of the block, and ENGINE_TRACE_COUNTER where you know the number. Begin the name with your module or game. No registration is needed: both show as soon as they run. [Profiling](../Technical/Profiling.md#add-your-own-zones) shows where to find them.

[`Engine/Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp`](../../Source/Features/Physics3D/Private/Physics3D/Subsystems/SPhysics3DSubsystem.cpp)

## Your own zone on the GPU

<!-- stop {"id": "trace-own-gpu", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanGridLibrary.cpp", "from": "void LVulkanGridLibrary::Draw(", "to": null, "mark": ["const MGpuZone Zone(*Pass.Frames, Pass.Commands, \"GPU.Grid\");"], "checked": "5ed5da9313c3"} -->

Commands for the GPU run later, so a normal zone only times how long it took to record them. MGpuZone, in the block that records the commands, writes a timestamp before the first of them and one after the last. Use it for a pass that you add to the Rendering module. Other modules cannot include it.

The name is also the label of these commands in a graphics debugger. A frame has room for a fixed number of GPU zones. The rest have only the label, and the log says so once.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanGridLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanGridLibrary.cpp)
