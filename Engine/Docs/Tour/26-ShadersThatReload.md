# Shaders that reload

<!-- route {"id": "shaders", "family": "picture"} -->

*From a .slang file to the GPU, and again while the game runs.*

The build compiles each shader and puts it into the program, together with a list of where its data is. While the game runs, the engine watches the shader files, and a saved shader is on the screen a moment later.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [StartPlatform](02-Startup.md#startplatform)

<!-- stop {"id": "platform"} -->

## The shader is in the program

<!-- stop {"id": "shaders-embed", "file": "Engine/Source/Programs/MoonBuild/Shaders.cs", "from": "public static void Embed(", "to": 27, "mark": ["Base + \".spv.h\"", "Spirv[]", "AddFields(", "Layout[]"], "checked": "771bcafb475e"} -->

A program needs no shader files beside it. The build compiles each .slang file that has an entry point, and this function writes the result as two C++ headers. The first holds the compiled code as one array of numbers. The second lists the fields of each struct that the shader reads, with their place and size. When the renderer starts, it makes its pipelines from these arrays. The headers are written only when they change, so the C++ files that include them do not compile again without need.

[`Engine/Source/Programs/MoonBuild/Shaders.cs`](../../Source/Programs/MoonBuild/Shaders.cs)

## One struct in two languages

<!-- stop {"id": "shaders-match", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScenePipelines.cpp", "from": "// Each struct the scene's shaders read places its fields where they do", "to": "Matches<FDrawLight>(", "mark": ["FSceneConstants", "FDrawLight", "MeshLayout"], "checked": "b5224d60cf0b"} -->

C++ fills a struct, and the shader reads the same bytes. If someone adds a field on one side only, all later fields are wrong, and the picture shows strange things with no error. So the compiler compares the C++ struct with the list from the header. It finds the places of the members without any macro on them. A mistake stops the build and does not reach the screen. A program that runs checks a changed shader too: `FShaderStructs` reads the places of the fields from the compiled code and compares them with the shader in the program. If they differ, the old shader stays and the log says to build again.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScenePipelines.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScenePipelines.cpp)

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## Changed files, each frame

<!-- stop {"id": "shaders-poll", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MRenderer.cpp", "from": "if (ShaderReloader.IsValid())", "to": 7, "mark": ["ShaderReloader->Update()", "Frames->ReloadShader("], "checked": "e0872fa6b8ff"} -->

The renderer asks at the start of each frame if a shader is compiled, and hands it on. When something is wrong, the log has the message and the old shader stays, so a typing mistake does not stop the game. Only the shaders of the engine reload. A Shipping build has none of this.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MRenderer.cpp)

## Shared shader code

<!-- stop {"id": "shaders-find", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MShaderReloader.cpp", "from": "TArray<FString> MShaderReloader::FindShadersToCompile(", "to": "Shaders.AddUnique(Shader);", "mark": ["Contains(\"[shader(\")", "import {};", "FindShadersToCompile(File)"], "checked": "bfc80b894fb2"} -->

Most lighting code is in files that other shaders import. Such a file has no entry point, so it cannot be compiled alone. The engine then looks for the files that import it, and for the files that import those, and compiles each shader that it finds. That is why a change in `Lighting.slang` reloads more than one shader.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MShaderReloader.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MShaderReloader.cpp)

## Compiling beside the game

<!-- stop {"id": "shaders-compile", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MShaderCompile.cpp", "from": "MShaderCompile::Start(", "to": null, "mark": ["Desc.Arguments", "MProcess::Create(Desc)"], "checked": "607b06425774"} -->

The compiler is its own program, so the game goes on while it works. The engine keeps the object that this function returns, and looks at it each frame. If you save again before it is done, the engine lets go of that object. This stops the old run, because its result is already out of date. The target and the optimization are the same as in the build, so the shader that you see now is the one that you get when you build. The compiler also looks its own output over, because a shader that breaks the rules can crash the graphics driver.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MShaderCompile.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MShaderCompile.cpp)

## All pipelines or none

<!-- stop {"id": "shaders-swap", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanPipelines.cpp", "from": "TOptional<FString> MVulkanPipelines::TakeReloaded()", "to": null, "mark": ["StartReload(*Reloads[0])", "Batch->IsDone()", "Batch->Take()", "Device.ReleaseLater(", "*Done->Targets[Index] = Made.GetValue()[Index];"], "checked": "38dac65908ab"} -->

One shader file can serve many pipelines. The graphics driver can take seconds to make one, so other threads do it, and the old pipelines draw until then. This function looks at them once each frame. Only when each new one works do they all take the place of the old ones, so the picture is never half old and half new. The GPU may still draw with the old pipelines, so they are destroyed a few frames later.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanPipelines.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanPipelines.cpp)

## Images from the old shader

<!-- stop {"id": "shaders-kept", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScene.cpp", "from": "void MVulkanScene::UseReloaded(", "to": null, "mark": ["State.ShadowKey.Reset()", "State.SkyAir.Reset()", "CloudNoise.bDrawn = false"], "checked": "1c7935a693da"} -->

Some images are kept over many frames: shadow pages, sky tables, the noise of the clouds. A new shader would change nothing on the screen while its old result is still there. So the engine forgets those images, and the next frame makes them again. If you add a pass that keeps an image, add its shader here.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScene.cpp)

## The smallest full screen shader

<!-- stop {"id": "shaders-own-shader", "file": "Engine/Source/Engine/Rendering/Shaders/PostComposite.slang", "from": "import PostProcess;", "to": 18, "mark": ["import PostProcess;", "ConstantBuffer<FPostProcessInput>", "ScreenTriangle(", "ReadPicture("], "checked": "98f4ef31e5a5"} -->

This shader draws one triangle that covers the picture, and copies the picture that it gets. Start your own post process from it. Put the file in the `Shaders` folder of your module, under a name that no other shader has, and change the color before you return it. For values from the game, use `FPostProcessConstants` with a struct of your own, which has room for 96 bytes.

[`Engine/Source/Engine/Rendering/Shaders/PostComposite.slang`](../../Source/Engine/Rendering/Shaders/PostComposite.slang)

[`Engine/Docs/Technical/Renderer.md`](../Technical/Renderer.md)

## Add a post process from a module

<!-- stop {"id": "shaders-own", "file": "Engine/Source/Engine/Rendering/Tests/PostProcessTests.cpp", "from": "static FPostProcessDesc MakePass(", "to": null, "mark": ["Desc.Shader", "Desc.Order", "Desc.Gather", "Out.Set(Parameters)"], "checked": "2b36e77d8995"} -->

This is the description of a pass, from a test of the engine. `Gather` runs one time each frame. It decides if the pass runs, and fills the struct that the shader reads. For your own pass, set `Shader` to the name of your file without its ending. Include the two headers of your shader, set `Spirv` to the array from the first, and compare your struct with the second by `LShaderLayoutLibrary::Matches`. Then register the description with `MPostProcessRegistry` in the `Register` function of your module. The passes run after the tonemapper, sorted by `Order`, and each one gets the picture of the one before.

Post processes show in the Lit view of the game camera. A shader of a module changes when you build, not when you save. For a pass inside the renderer, before the tonemapper, the technical page has the steps.

[`Engine/Source/Engine/Rendering/Tests/PostProcessTests.cpp`](../../Source/Engine/Rendering/Tests/PostProcessTests.cpp)

[`Engine/Docs/Technical/Renderer.md`](../Technical/Renderer.md)
