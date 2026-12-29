# Memory on the graphics card

<!-- route {"id": "gpu-memory", "family": "picture"} -->

*From bytes in your program to buffers and images that the GPU reads.*

The GPU works behind the CPU: while it draws one frame, your program already makes the next. So bytes cannot simply be written, and memory cannot simply be released. The engine has one answer to both: do it later, at a moment when no frame that is on its way can notice.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartPlatform](02-Startup.md#startplatform)

<!-- stop {"id": "platform"} -->

## Two kinds of buffer

<!-- stop {"id": "gpu-buffer", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp", "from": "TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateBuffer(", "to": null, "mark": ["TRANSFER_DST_BIT", "HOST_ACCESS_SEQUENTIAL_WRITE_BIT", "SHADER_DEVICE_ADDRESS_BIT", "AUTO_PREFER_DEVICE"], "checked": "16642f454fbc"} -->

With `bMapped`, the CPU writes the memory directly. This is for data that is new in each frame. Without it, the buffer is in memory that is fast for the GPU, and a copy command fills it. This is for data that stays, such as a mesh. Each buffer from this function has an address. A shader reads it like a pointer, so the engine need not bind a buffer before a draw. The library VMA takes the memory from the driver in large blocks and cuts them.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp)

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## [Sending one mesh](15-RenderingAMesh.md#sending-one-mesh)

<!-- stop {"id": "send-mesh"} -->

## One large page for many meshes

<!-- stop {"id": "gpu-page", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanAssetStore.cpp", "from": "TResult<void> MVulkanAssetStore::AllocateMeshSpace(", "to": null, "mark": ["TakeSpace(Candidate.VertexSpace", "vmaVirtualFree", "Range.Page = Page", "CreateMeshPage"], "checked": "75586aa9c441"} -->

A mesh gets no buffers of its own. It gets a range in a page. A page is a set of large buffers that many meshes share: two for the vertices and one for the indices. So one draw call can cover many meshes, and only the numbers in it differ. The function tries each page in turn. If the vertices fit and the indices do not, it gives the vertices back and goes on. If no page has room, it makes a new one, larger than usual for a mesh that needs it.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanAssetStore.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanAssetStore.cpp)

## Bytes that travel later

<!-- stop {"id": "gpu-upload", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceCopies.cpp", "from": "TResult<void> MVulkanDevice::UploadLater(uint64 Owner, VkDeviceSize Bytes", "to": null, "mark": ["CreateStagingBuffer", "Fill(", "BufferCopies.Add", "LimitCopies"], "checked": "cb05eb374f61"} -->

The function `Fill` writes the bytes into a staging buffer, which the CPU can reach, and the copy waits on a list for the next frame. The caller writes straight into it, so nothing is copied twice, and does not wait for the GPU. A level that loads could collect far too much this way. So when more than 128 MiB wait, `LimitCopies` sends them immediately and waits until they are done.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceCopies.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceCopies.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## The copies of a frame

<!-- stop {"id": "gpu-copies", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceCopies.cpp", "from": "TArray<TUniquePtr<FVulkanBuffer>> MVulkanDevice::RecordCopies(", "to": "BufferCopies.Clear();", "mark": ["RecordRuns", "Copied.Add(MoveTemp(Copy.Bytes))", "STAGE_2_COPY_BIT", "LVulkanBarriersLibrary::Record"], "checked": "d4bbdeb2ebf6"} -->

The waiting copies are the first commands of the frame, so all that is drawn after them finds the new data. One barrier stands behind all the buffer copies, and not one for each. None is needed before them, because a new mesh goes only where no earlier frame reads: its range was free. The images follow below, each with barriers of its own. The staging buffers are still needed when the GPU gets here, so the function gives them back, and the frame releases them later.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceCopies.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceCopies.cpp)

## Two frames on their way

<!-- stop {"id": "gpu-frames", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp", "from": "void MVulkanFrames::BeginFrame(", "to": "AcquiredImage.Reset();", "mark": ["FrameNumber % FramesInFlight", "vkWaitForFences", "CollectGarbage(Slot.FrameNumber)", "Device.BeginFrame(FrameNumber)"], "checked": "ef8c4cc90474"} -->

This runs when the next frame starts to draw. There are two slots, and frames use them in turn. Before the CPU uses a slot again, it waits for the fence of the frame that had it. So at most two frames are on their way: the GPU draws one while the CPU prepares the next. More slots would let the CPU run farther ahead, and your input would show later. This wait is also the one place where the engine knows for certain what the GPU no longer reads: that frame, and all before it.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanFrames.cpp)

## Released when nobody reads it

<!-- stop {"id": "gpu-release", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp", "from": "void MVulkanDevice::ReleaseLater(TFunction<void()> Release)", "to": 29, "mark": ["Waiting.Frame = CurrentFrame", "Released.Add", "Released[Index].Frame <= FinishedFrame", "Release();"], "checked": "5d73e4d44272"} -->

A release is only a function with the number of the current frame. When the GPU is done with that frame, the function runs. So no code asks whether something is still in use. A buffer, an image, the range of a mesh in its page and the place of a texture all go back this way. A release can queue another release, so the loop goes on until none is due.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp)

## A number for a texture

<!-- stop {"id": "gpu-index", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp", "from": "void MVulkanDevice::AddTexture(", "to": 16, "mark": ["FreeTextureIndices.Pop()", "NextTextureIndex < MaxTextures", "Image.TextureIndex = 0"], "checked": "e3e4837cd767"} -->

Shaders read all textures from one array, so a material holds only a number. This function gives an image its number: one that became free, or the next. When the image is released, its number becomes free again, but not before the GPU is done with it. The array has 4096 places. When all are taken, the engine writes an error, and the newest texture draws as white. The program goes on.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanDeviceMemory.cpp)

## A texture of your own

<!-- stop {"id": "gpu-own-texture", "file": "Engine/Source/Programs/Launcher/Private/Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.cpp", "from": "void LProjectBrowserLibrary::LoadPicture(", "to": null, "mark": ["LImageFileLibrary::Load(File)", "Renderer.CreateTexture", "Texture.StealValue()"], "checked": "1a4db1e884ca"} -->

Assets get their textures without your help. For a picture that is no asset, such as this one of a project in the Launcher:

1. Fill an `FImage`: load a file, or write its pixels in code.

2. Call `CreateTexture` of the renderer on the main thread, with a name that debug tools show.

3. Keep the `TUniquePtr<ATextureAsset>` as long as you draw it, and then let it go. Its destructor calls the release that waits for the GPU.

If the pixels change often, use `CreateChangingTexture`, and give the changed areas to `ChangeTexture`.

[`Engine/Source/Programs/Launcher/Private/Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.cpp`](../../Source/Programs/Launcher/Private/Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.cpp)

## A buffer of your own

<!-- stop {"id": "gpu-own-buffer", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShapesLibrary.cpp", "from": "void LVulkanShapesLibrary::Upload(", "to": null, "mark": ["FVulkanViewSlot& InFlight", "ReserveBuffer", "InFlight.Shapes->Mapped", "FlushBuffer"], "checked": "862feaa820e4"} -->

Inside the renderer, a new pass often needs data that changes in each frame. This is all it takes, here for the debug shapes:

1. Put a `TUniquePtr<FVulkanBuffer>` in `FVulkanViewSlot`. Each view has one slot for each frame on its way, so you never write what the GPU reads. The scene releases the buffers of a slot when its view is gone.

2. Call `ReserveBuffer` with the bytes you need. It makes the buffer, or a larger one when the old one is too small. Its content is then gone, so write all of it.

3. Write through `Mapped`, and call `FlushBuffer`.

4. Give the address of the buffer to your shader.

For data that never changes, use `CreateBuffer` without `bMapped`, and `Upload`, which waits for the GPU. See [Add a pass](../Technical/Renderer.md#add-a-pass).

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShapesLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShapesLibrary.cpp)
