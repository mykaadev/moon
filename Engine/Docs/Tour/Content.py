"""The words of the source tour: its stops, its routes and the map. Tour.py adds the code.

It is documentation for visitors of the portfolio, so it speaks of the engine only: no other engine, and none of the
sample projects. Tour.py checks that.

A stop is s(id, title, source, highlights, text):
  source      (file, start, end): the excerpt runs from the first line with the text start to the next line with
              the text end, or for end lines, or, when end is None, to the closing brace at the start of a line
  highlights  each line of the excerpt with one of these texts is marked

A route is (id, title, family, subtitle, summary, stops).
"""

STOPS = {}


def s(id, title, source, highlights, text):
    STOPS[id] = dict(title=title, source=source, highlights=highlights, text=text)


s("build-sh", "Build.sh",
  ("Engine/Build.sh", "# Configure only the first time", 15),
  ["cmake -S", "cmake --build"],
  "Builds everything with one command: it finds the project, configures CMake the first time, and builds. "
  "With --run it starts the program too.")

s("build-project", "A project's build file",
  ("T:CMakeLists.txt", "include(\"${ENGINE_DIR}", "engine_project("),
  ["engine_project("],
  "A project's whole build setup is one call.")

s("build-module", "A module's build file",
  ("E:Physics3D/CMakeLists.txt", "engine_module(", 4),
  ["PUBLIC_DEPS", "PRIVATE_DEPS"],
  "Names a module and the modules it depends on.")

s("engine-module", "engine_module",
  ("C:EngineModule.cmake", "function(engine_module Name)", "set_property(GLOBAL APPEND PROPERTY ENGINE_STARTUP_MODULES"),
  ["file(GLOB_RECURSE Sources", "add_library(${Name} STATIC", "M${Name}Module.cpp"],
  "Compiles the files of a module into a library and looks for a startup file. Files are found by folder, "
  "so adding one needs no change to the build.")

s("engine-project", "engine_project",
  ("C:EngineModule.cmake", "function(engine_project Name)", "_engine_add_module_list(${Name}Game)"),
  ["file(GLOB ModuleFiles", "GameMain.cpp.in", "add_executable(${Name}Game"],
  "Finds a project's modules, fills in the main() template, and links the game. The editor is built the "
  "same way, from the same modules.")

s("lists", "Generating the list",
  ("C:EngineModule.cmake", "function(_engine_write_module_lists)", "endfunction()"),
  ["_engine_order_module", "CreateModule${Module}", "file(WRITE"],
  "CMake writes the list. For each program, it walks the linked modules in dependency order and generates "
  "one line of C++ for each module with a startup file.")

s("linked", "The module list",
  ("E:World/Public/Modules/MModule.h", "Makes one of each module", "ShutdownAll("),
  ["CreateLinked()"],
  "CreateLinked makes every module of the program, with dependencies first. The build writes its body, so "
  "nothing is looked up at run time and no module can be missing. Only modules with startup code are "
  "listed.")

s("main-ed", "main() of the editor",
  ("C:Templates/EditorMain.cpp.in", "int main", 4),
  ["RunEditorProgram"],
  "The build writes main() for each program from a template, with the project's name filled in. The "
  "editor's main() hands over to RunEditorProgram, along with the function that makes the project's game.")

s("main-game", "main() of the game",
  ("C:Templates/GameMain.cpp.in", "int main", 4),
  ["RunGameProgram"],
  "The game's main() comes from a template too. It passes CreateGame, the function each project provides to "
  "make its game, so the engine can run a game without knowing its class.")

s("run-game", "RunGameProgram",
  ("P:Game/Private/GameProgram.cpp", "int RunGameProgram(", None),
  ["MakeProjectApplicationDesc", "MApplication::Create", "CreateGameFunction();", "Run(*Game)"],
  "Reads the project into a description, creates the application, creates the game, and runs it.")

s("desc", "The description of a run",
  ("P:Game/Private/GameProgram.cpp", "TResult<FApplicationDesc> MakeProjectApplicationDesc", None),
  ["FProjects::LoadDescriptor", "ContentDirectory =", "StartupScene =", "FApplicationCommandLine::Apply"],
  "Turns the project file into plain settings: where the content is, which scene opens first and where "
  "saves go. Command-line arguments are applied last, so they win.")

s("create", "MApplication::Create",
  ("E:Application/Private/Application/MApplication.cpp", "TResult<TUniquePtr<MApplication>> MApplication::Create(", None),
  ["StartPlatform", "StartProject", "StartUI"],
  "Startup runs in three parts, in a fixed order: the platform, the project, then the interface. If one "
  "fails, startup stops there and returns its error, which is what ENGINE_RETURN_IF_ERROR does.")

s("platform", "StartPlatform",
  ("E:Application/Private/Application/MApplication.cpp", "TResult<void> MApplication::StartPlatform()", None),
  ["MWindow::Create", "MRenderer::Create", "MJobSystem>"],
  "Opens the window, starts Vulkan on it, and starts the worker threads. Nothing above these classes knows "
  "about Vulkan or the operating system's windows.")

s("project", "StartProject",
  ("E:Application/Private/Application/MApplication.cpp", "TResult<void> MApplication::StartProject()", None),
  ["MAssetRegistry::Create", "WatchFiles", "StartModules();", "ResetWorld();"],
  "Starts everything that belongs to the project. Assets are listed first, then modules register their "
  "types, and the world is made last, since it has to know every type it may hold.")

s("modules-start", "StartModules",
  ("E:Application/Private/Application/MApplication.cpp", "void MApplication::StartModules()", None),
  ["CreateLinked", "RegisterAllTypes", "StartupAll"],
  "Gets the list of modules, lets each one register its types, then starts each one. FModuleContext carries "
  "the services a module may use at startup, such as assets, audio and jobs.")

s("ui", "StartUI",
  ("E:Application/Private/Application/MApplication.cpp", "TResult<void> MApplication::StartUI()", None),
  ["MUIContext::Create", "SDeveloperTools::Create"],
  "Starts the interface: fonts, style, saved layouts and the developer panels. Shipping builds leave the "
  "developer panels out.")

s("run", "MApplication::Run",
  ("E:Application/Private/Application/MApplication.cpp", "int32 MApplication::Run(", None),
  ["StartRun(Client)", "while", "RunFrame(Client)"],
  "The life of the program: start, run frames until something asks to exit, shut down. The client is either "
  "the game or the editor.")

s("start-run", "StartRun",
  ("E:Application/Private/Application/MApplication.cpp", "void MApplication::StartRun(", None),
  ["bLoadStartupScene", "Client.OnStart(*this)"],
  "Loads the first scene, then calls the client's OnStart. A game therefore finds its scene already in the "
  "world.")

s("load-scene", "LoadScene",
  ("E:Application/Private/Application/MApplication.cpp", "TResult<int32> MApplication::LoadScene(", None),
  ["FindSourcePath", "FScene::Load"],
  "Finds the file of a scene's id and loads it into the world.")

s("game-start", "The game starts",
  ("T:Source/__ProjectName__/Private/Game/M__ProjectName__Game.cpp", "void M{{ProjectName}}Game::OnStart(", "IMPLEMENT_GAME"),
  ["::OnStart(", "IMPLEMENT_GAME"],
  "The game class that a new project begins with. It cannot tell whether it runs on its own or inside the "
  "editor.")

s("frame", "RunFrame",
  ("E:Application/Private/Application/MApplication.cpp", "void MApplication::RunFrame(", None),
  ["PollEvents(", "UpdateActions(", "RunFixedSteps(Client", "UpdateFrame(Client", "RenderFrame(Client", "Renderer->EndFrame"],
  "One frame: read the input, turn it into actions, run the fixed steps, update, draw, and show the "
  "picture. The remaining branches handle benchmarks and a minimized window.")

s("run-ed", "RunEditorProgram",
  ("P:Editor/Private/EditorProgram.cpp", "int RunEditorProgram(", None),
  ["bDrawWorld = false", "bLoadStartupScene = false", "MApplication::Create", "MEditor Editor", "Run(Editor)"],
  "Describes the window and what to open, creates the application, and runs it with an MEditor.\n\n"
  "The editor and the game run the same MApplication. They differ only in the client passed to Run, and in "
  "two switches: in the editor, the application neither draws the world nor loads the first scene, because "
  "the editor does both.")

s("macro", "IMPLEMENT_MODULE",
  ("E:World/Public/Modules/MModule.h", "#define IMPLEMENT_MODULE", 2),
  ["MakeUnique<ModuleClass>"],
  "Ends every module file. It defines the function that the generated list calls to make the module. The "
  "module's name comes from the build.")

s("mod-all", "Registering, then starting",
  ("E:World/Private/Modules/MModule.cpp", "void MModule::RegisterAllTypes", "FLog::Info"),
  ["RegisterTypes(Types)", "Startup(Context)"],
  "Two separate loops. Every module registers its types before any module starts, so a module's Startup can "
  "rely on all types being known.")

s("mod-game", "A game's module",
  ("T:Source/__ProjectName__/Private/M__ProjectName__Module.cpp", "class M{{ProjectName}}Module", "IMPLEMENT_MODULE"),
  ["RegisterTypes", "IMPLEMENT_MODULE"],
  "The module that a new project begins with. It registers the game's types, so the editor can add, show "
  "and save them.")

s("types-list", "A module's types",
  ("E:Physics3D/Private/Physics3D/MPhysics3D.cpp", "void MPhysics3D::RegisterComponents(", None),
  ["Types.Register<"],
  "The components that 3D physics adds to the engine, one line each. Registering a type makes it available "
  "to scenes and to the editor.")

s("mod-physics", "An engine module",
  ("E:Physics3D/Private/MPhysics3DModule.cpp", "class MPhysics3DModule", "IMPLEMENT_MODULE"),
  ["RegisterTypes", "Startup(", "IMPLEMENT_MODULE"],
  "3D physics plugs in exactly as a game does: RegisterTypes adds its components, and Startup adds its "
  "subsystem. The world's own code never mentions physics.")

s("ed-start", "MEditor::OnStart",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::OnStart(", None),
  ["MakeDocument()", "MCommands>", "CreatePanels();", "RegisterCommands();", "OpenFirstScene();"],
  "Assembles the editor: the scene document with its undo history, the commands, the panels, and the first "
  "scene.")

s("mod-commands", "Module commands",
  ("P:Editor/Private/MEditorCommands.cpp", "void MEditor::RegisterCommands()", None),
  ["GetModules()", "Module->RegisterCommands"],
  "After the editor registers its own commands, each module may add more. They appear in the command "
  "palette and can have shortcuts.")

s("register-type", "Register<T>()",
  ("E:World/Public/Components/MComponentRegistry.h", "void Register()", 22),
  ["GetStruct<ComponentType>", "TIsDerivedFrom<ComponentType, MBehavior>", ".Find = &FindOn"],
  "Stores how to find, add and remove one type on an entity. The editor and the scene loader can then work "
  "with a component by its name, without knowing its C++ type.")

s("camera-h", "A behavior",
  ("E:Input/Public/Input/MFreeCamera.h", "class MFreeCamera final", "float TurnRate"),
  ["final : public MBehavior", "void OnSetup()", "void OnUpdate(", "MPROPERTY("],
  "The engine's free camera. A behavior derives from MBehavior and overrides the events it needs. Members "
  "marked MPROPERTY can be edited and are saved with the scene.")

s("describe", "MPROPERTY and reflection",
  ("E:Core/Public/Reflection/Library/FReflection.h", "template for (constexpr std::meta::info Member", "Property.Category ="),
  ["template for", "annotations_of_with_type", "DescribeValue", "identifier_of(Member)"],
  "This loop runs inside the compiler. Using C++26 reflection, it walks a class's members, keeps the ones "
  "marked MPROPERTY, and records the name, type and category of each. No code generator is involved.")

s("details-blocks", "The Details panel",
  ("P:Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "    // One block for each component, then", "AddEditHooks(Data"),
  ["Types.GetParts(Entity)", ".Struct = Type.Struct", ".Component = Part.Object", "AddEditHooks"],
  "Shows one block for each component of the selected entity, made from its properties. No type needs any "
  "interface code of its own.")

s("start-new", "StartNew",
  ("E:World/Private/World/MWorldSteps.cpp", "void MWorld::StartNew()", None),
  ["Behavior.OnSetup();", "Behavior.OnStart();"],
  "New behaviors start in rounds: all of them get OnSetup before any gets OnStart. By OnStart, every entity "
  "is ready to be used.")

s("run-group", "RunGroup",
  ("E:World/Private/World/MWorldSteps.cpp", "void MWorld::RunGroup(", None),
  ["ForEachSubsystem(Run, Group)", "Behavior.OnFixedUpdate", "Behavior.OnUpdate"],
  "Within a group, subsystems run first, then behaviors in the order they were added. Disabled behaviors "
  "and inactive entities are skipped. This loop calls each behavior's OnUpdate.")

s("camera-cpp", "A behavior's update",
  ("E:Input/Private/Input/MFreeCamera.cpp", "void MFreeCamera::OnUpdate(", None),
  ["Edit<FTransformComponent>()", "Local.Location +="],
  "Reads the player's input and moves the camera. Get reads a component, and Edit changes it and tells the "
  "engine that it changed.")

s("rescan", "Finding the assets",
  ("E:Assets/Private/Assets/MAssetRegistry.cpp", "TResult<void> MAssetRegistry::Rescan()", None),
  ["ListFiles(ContentDirectory", "IsMetaPath", "Entries.Add"],
  "Walks the content folder and reads every .meta file. Each asset has one beside it, holding its id and "
  "type. Assets are referred to by id, so files can be moved and renamed freely.")

s("asset-enum", "The asset types",
  ("E:Assets/Public/Assets/AssetsTypes.h", "enum class EAssetType", 14),
  ["Mesh,"],
  "The kinds of asset the engine knows.")

s("asset-table", "Types and files",
  ("E:Assets/Private/Assets/Library/FAssetTypes.cpp", "static constexpr FAssetTypeInfo AssetTypes[]", "static_assert(std::size"),
  ["\"Flipbook\"", "static_assert"],
  "The name and file extensions of each type. A static_assert checks at compile time that every type has "
  "its row.")

s("importer", "Importing",
  ("E:Authoring/Private/AssetImport/Library/FAssetImporter.cpp", "TResult<int32> FAssetImporter::ImportNewFiles", "return Created"),
  ["FromFileExtension", "FAssetId::New()", "FAssetMetaFile::Save"],
  "Any file in the content folder with a known extension and no .meta file gets one, with a new id. Files "
  "dropped in while the editor runs appear at once.")

s("asset-load", "Loading an asset",
  ("E:World/Private/Flipbooks/MFlipbookLibrary.cpp", "const FFlipbook* MFlipbookLibrary::Find(", None),
  ["Flipbooks.Find(Id)", "Assets.LoadText", "FFlipbooks::Parse"],
  "A library keeps what it has read. The first request for an id reads the file into a struct. A file that "
  "cannot be read is remembered, so its error is logged once.")

s("asset-reload", "Reloading an asset",
  ("E:World/Private/Flipbooks/MFlipbookLibrary.cpp", "void MFlipbookLibrary::ForgetChanged()", None),
  ["GetChangedAssets", "Flipbooks.Remove"],
  "Hot reload: changed assets are forgotten, and the next request reads them again.")

s("cb-open", "Opening an asset",
  ("P:Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp", "FRunResult FContentBrowserSteps::OpenAsset(", None),
  ["asset.open"],
  "Double-clicking in the Content Browser runs the asset.open command with the asset's id.")

s("asset-open", "Choosing the editor",
  ("P:Editor/Private/MEditorCommands.cpp", "if (Entry->Type != EAssetType::Scene && Entry->Type", "return FCommandResult{};"),
  ["asset.view", "prefab.edit", "scene.open"],
  "Picks the editor for the asset's type. Prefabs and scenes have editors of their own, and other types "
  "open in the Asset Viewer.")

s("asset-viewer", "The Asset Viewer",
  ("P:Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp", "TResult<FCommandResult> FAssetViewer::Open(", None),
  ["Viewable[]", "Data.Asset =", "MakePreview", "FocusPanel"],
  "Shows any asset: its name, its size and what uses it. Some types add more, such as the preview world of "
  "a mesh.")

s("asset-icon", "Colors and icons",
  ("P:Editor/Private/Common/Library/FAssetThumbnails.cpp", "FColor FAssetThumbnails::GetTypeColor(", "EUIIcon FAssetThumbnails::GetTypeIcon("),
  ["case EAssetType::Mesh"],
  "How each type looks in the Content Browser.")

s("asset-tab", "An asset's editor",
  ("P:Editor/Private/Common/UI/SEditorPanel.cpp", "void SEditorPanel::Start()", None),
  ["MakeTabs()"],
  "An asset editor is a panel, with a command that opens it on one asset.")

s("object-files", "Reading the files",
  ("E:World/Private/Scenes/Library/FScene.cpp", "TResult<TArray<FString>> FScene::ReadObjectFiles(", None),
  ["GetObjectsDirectory", "ReadTextFile"],
  "A scene keeps one text file for each entity, in a folder beside the .scene file. They are all read into "
  "memory first.")

s("read-objects", "From text to entities",
  ("E:World/Private/Scenes/Library/FScene.cpp", "TResult<TArray<MEntity>> FScene::ReadObjects(", None),
  ["ReadEntities", "SetParent", "RefreshTransforms"],
  "All entities are made first and attached to their parents second, because a child's file may be read "
  "before its parent's.")

s("make-entity", "Entities and prefabs",
  ("E:World/Private/Scenes/Library/FSceneText.cpp", "MEntity FSceneText::MakeEntity(", None),
  ["Prefabs->Instantiate", "World.CreateEntity"],
  "If the text names a prefab, the prefab is made and the entity's own changes go on top. Otherwise, this "
  "makes an empty entity.")

s("read-components", "From text to components",
  ("E:World/Private/Scenes/Library/FSceneText.cpp", "TResult<void> FSceneText::ReadComponents(", None),
  ["FindOrAddPart", "FPropertyText::Read", "is skipped"],
  "Looks up each component by name in the registry, adds it, and sets its properties. Unknown names are "
  "skipped with a warning.")

s("ed-panels", "CreatePanels",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::CreatePanels()", None),
  ["SViewportPanel", "SOutlinerPanel", "SDetailsPanel", "Panel->Start()"],
  "Creates the editor's panels, one line each.")

s("panel-start", "SEditorPanel::Start",
  ("P:Editor/Private/Common/UI/SEditorPanel.cpp", "void SEditorPanel::Start()", None),
  ["MakeTabs()", "Panels.Register"],
  "The base class of the editor's panels. It asks the panel which tabs it has and adds each one to the "
  "panel registry. Stop removes them.")

s("first-scene", "OpenFirstScene",
  ("P:Editor/Private/MEditorProject.cpp", "void MEditor::OpenFirstScene()", None),
  ["GetStartupScene", "GetSceneDocument().Open(File)"],
  "Opens the project's startup scene into the edit world, or an empty untitled scene if there is none.")

s("update", "UpdateFrame",
  ("E:Application/Private/Application/MApplication.cpp", "void MApplication::UpdateFrame(", None),
  ["Client.OnUpdate", "GameWorld->Update"],
  "Runs once a frame, for everything that has to look smooth: cameras, animation and menus. In the editor, "
  "this is where the panels are drawn.")

s("ed-update", "MEditor::OnUpdate",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::OnUpdate(", None),
  ["RunShortcuts();", "Toolbar->Draw();", "Game->OnUpdate", "EditUpdate"],
  "The editor's own update: shortcuts, changed files and the toolbar. During play, it passes the update on "
  "to the game.")

s("draw-panels", "Drawing the panels",
  ("E:UI/Private/UI/MUIContextPanels.cpp", "void MUIContext::DrawPanels()", None),
  ["DockSpaceOverViewport", "DrawPanel(List[Index])"],
  "Once a frame, each open panel is drawn. The interface is immediate mode: a panel describes its whole "
  "content every frame, so it never has to be kept in step with the data behind it.")

s("ed-view", "The viewport",
  ("P:Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp", "void SViewportPanel::RenderPane(", None),
  ["SetRenderTarget(Pane.Picture", "RenderGame(", "RenderEditView("],
  "Draws a world into an image, which the panel then shows. During play it shows the game through the "
  "game's camera. Otherwise it shows the edit world through the editor's camera.")

s("maketabs", "A panel describes itself",
  ("P:Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp", "TArray<FUIPanelDesc> SProblemsPanel::MakeTabs()", None),
  [".Id =", ".Title", ".DefaultDock", ".Draw"],
  "The Problems panel: an id, a title, an icon, where it docks at first, and the function that draws it. "
  "Nothing more is needed for a panel.")

s("panel-registry", "The panel registry",
  ("E:UI/Private/UI/MUIPanelRegistry.cpp", "void MUIPanelRegistry::Register(", None),
  ["IsSavedIn(SavedOpen)", "Panels.Add"],
  "Holds every panel and whether it is open. As a panel registers, the registry restores whether it was "
  "open in the last session.")

s("panel-draw", "A panel's Draw",
  ("P:Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp", "void SProblemsPanel::Draw()", None),
  ["FProblems::GetViews", "if (SUI::Button", "FProblems::Select"],
  "SUI::Button draws a button and returns true in the frame it is pressed. The panel class only draws. What "
  "its buttons do lives in a library, FProblems, and every panel is split this way.")

s("panel-lists", "The Window menu",
  ("P:Editor/Private/MainWindow/Library/FMainWindow.cpp", "static constexpr FStringView WorkPanels", 9),
  ["WorkPanels", "UnlistedPanels"],
  "The Window menu groups the panels by these lists.")

s("poll-events", "Reading the events",
  ("E:Input/Private/Input/MInput.cpp", "bool MInput::PollEvents(", None),
  ["SDL_PollEvent", "UI.ProcessEvent", "!SUI::WantsKeyboard()", "OnKeyEvent"],
  "Collects every input event since the last frame. The interface sees each one first, so typing in a text "
  "box does not reach the game.")

s("actions", "From keys to actions",
  ("E:Input/Private/Input/MInputActions.cpp", "void MInputActions::Update(", None),
  ["GetReadOrder()", "ReadBinding", "UpdateBinding", "FinishAction"],
  "Game code asks for actions, such as Move, and contexts decide which keys feed them. The contexts are "
  "read by priority, and one can consume a key so those below never see it.")

s("fixed", "RunFixedSteps",
  ("E:Application/Private/Application/MApplication.cpp", "void MApplication::RunFixedSteps(", None),
  ["TakeFixedSteps", "Client.OnFixedUpdate", "GameWorld->FixedUpdate"],
  "Physics and game rules run 60 times a second at any frame rate. A slow frame may run several steps and a "
  "fast one none. The client steps first, then the world.")

s("run-step", "MWorld::RunStep",
  ("E:World/Private/World/MWorldSteps.cpp", "void MWorld::RunStep(", None),
  ["StartNew();", "PrePhysics", "ETickGroup::Physics", "PostPhysics", "ETickGroup::Late", "ApplyPendingDestroys"],
  "One step of the world. New behaviors start, then four groups run in order: before physics, physics, "
  "after physics, and late. Destroyed entities are removed at the very end, so nothing disappears while "
  "other code still uses it.")

s("render", "RenderFrame",
  ("E:Application/Private/Application/MApplication.cpp", "void MApplication::RenderFrame(", None),
  ["PollChanges", "Desc.bDrawWorld", "DrawWorld(Client)", "Client.OnRender(*Renderer)", "RenderUI"],
  "Picks up changed files, then draws. A game lets the application draw the world, while the editor draws "
  "it inside its viewport. The interface goes on top.")

s("game-draw", "FGameDrawing::Draw",
  ("E:Application/Private/Application/Library/FGameDrawing.cpp", "FRenderFrame FGameDrawing::Draw(", None),
  ["FRenderFrames::Build", "DrawMeshes(World, Frame)", "DrawSprites", "Client.OnRender(Renderer)"],
  "What a game draws, in order: 3D meshes, sprites, then its own drawing. The editor's viewport uses it "
  "too.")

s("submit", "Submitting the frame",
  ("E:Rendering/Private/Rendering/Vulkan/MVulkanFrames.cpp", "void MVulkanFrames::Submit(", "SubmitCommands(Slot)"),
  ["vkBeginCommandBuffer", "RecordPasses", "RecordUI", "vkEndCommandBuffer", "SubmitCommands"],
  "Vulkan begins here. The CPU records a list of commands and hands it to the GPU. The functions named "
  "Record only write commands, which the GPU carries out later.")

s("on-key", "Key state",
  ("E:Input/Private/Input/MInput.cpp", "void MInput::OnKeyEvent(", None),
  ["Current.Keys"],
  "Remembers each key as up or down, and keeps the state of the last frame. A key was just pressed if it is "
  "down now and was up then.")

s("camera-input", "Finding the actions",
  ("E:Input/Private/Input/MFreeCamera.cpp", "void MFreeCamera::OnSetup(", None),
  ["FindAction("],
  "The free camera looks up its actions by name. It never mentions a key, so the same code works with a "
  "keyboard and a gamepad.")

s("phys-sub", "Physics joins the world",
  ("E:Physics3D/Private/Physics3D/MPhysics3D.cpp", "void MPhysics3D::RegisterSubsystem(", None),
  ["RegisterSubsystem<MPhysics3D>", "ETickGroup::Physics", ".UsedWith"],
  "Adds physics as a subsystem in the world's Physics group. UsedWith means that a world without bodies "
  "never creates a simulation.")

s("phys-step", "One physics step",
  ("E:Physics3D/Private/Physics3D/MPhysics3D.cpp", "void MPhysics3D::OnFixedUpdate(", None),
  ["TakeFromEntities", "b3World_Step", "WriteToEntities", "FireEvents"],
  "Copy changed entities in, simulate with Box3D, copy the results out, and report the collisions.")

s("phys-take", "Entities to bodies",
  ("E:Physics3D/Private/Physics3D/MPhysics3D.cpp", "void MPhysics3D::TakeFromEntities(", None),
  ["WatchChanges", "TakeChanges", "TakeEntity(Entity"],
  "The world lists the entities whose components changed, and physics takes only those.")

s("phys-write", "Bodies to entities",
  ("E:Physics3D/Private/Physics3D/MPhysics3D.cpp", "void MPhysics3D::WriteBody(", None),
  ["SetIfChanged", "Velocity"],
  "Writes the simulation's result to the entity's transform and velocity. SetIfChanged leaves resting "
  "bodies untouched.")

s("phys-events", "Collision events",
  ("E:Physics3D/Private/Physics3D/MPhysics3DEvents.cpp", "void MPhysics3D::FireEvents(", None),
  ["FireTouchBegin(World, Contact.A", "FireTouchEnd"],
  "Both sides of a collision are told once the simulation is done, so an event may safely move or destroy "
  "entities.")

s("gate", "Listening for a collision",
  ("E:Physics3D/Tests/MPhysics3DTest.h", "class MPhysics3DTestGate", "void OnLeft(MEntity Other)"),
  ["OnTouchBegin.Add", "OnTouchEnd.Add"],
  "A behavior from the engine's tests. It subscribes to its entity's touch events in OnSetup, then counts "
  "what enters and leaves.")

s("press-play", "The Play button",
  ("P:Editor/Private/MainWindow/Library/FMainWindow.cpp", "void FMainWindow::PressPlay(", None),
  ["play.start"],
  "The button runs a command by name. The shortcut, the command palette and scripts run the same command.")

s("run-command", "MCommands::Run",
  ("E:Authoring/Private/Commands/MCommands.cpp", "TResult<FCommandResult> MCommands::Run(FStringView Id, const", None),
  ["Find(Id)", "CanRun()", "MScopedTransaction", "Function(Arguments)"],
  "Every action in the editor goes through here. It checks the inputs and whether the command may run now, "
  "then runs it. Undoable commands are wrapped in an undo step.")

s("play-command", "The play.start command",
  ("P:Editor/Private/MEditorCommands.cpp", ".Id = \"play.start\"", 21),
  [".Id =", ".Shortcut", "Play(bSimulate"],
  "A command is data: an id, a title, a shortcut, its inputs, and the function to run.")

s("play", "MEditor::Play",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::Play(", None),
  ["CopyIntoPlayWorld", "Game = CreateGame();", "Game->OnStart"],
  "Copies the scene into a second world, makes the game, and starts it. The function that makes the game is "
  "the one main() passed in.")

s("copy-world", "Copying the world",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::CopyIntoPlayWorld(", None),
  ["ResetWorld()", "WriteObject", "ReadObjects"],
  "Every entity is written out as text, as if saving, and read into an empty world, as if loading. The edit "
  "world is never touched, so stopping always restores the scene.")

s("ed-fixed", "Stepping the game",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::OnFixedUpdate(", None),
  ["IsWorldSteppingNow()", "Game->OnFixedUpdate"],
  "The application steps the editor, and the editor steps the game. Pausing stops the world's steps, and "
  "stepping once allows a single one.")

s("render-game", "Drawing the game in the viewport",
  ("P:Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp", "void SViewportPanel::RenderGame(", None),
  ["FGameDrawing::Draw"],
  "The viewport uses the same FGameDrawing::Draw as a standalone game, so the game looks the same in both.")

s("stop", "MEditor::Stop",
  ("P:Editor/Private/MEditor.cpp", "void MEditor::Stop()", None),
  ["Game->OnShutdown", "ResetWorld();", "Game.Reset();"],
  "Ends the game, removes its world, then destroys the game object. The game outlives its world because "
  "behaviors may still use it as they shut down.")

s("details-draw", "Drawing the properties",
  ("P:Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp", "void SDetailsPanel::DrawComponents(", 18),
  ["SPropertyGrid::Draw", "OnBeforeEdit", "AfterEdit"],
  "Draws a property grid for each component. OnBeforeEdit is called just before a value changes.")

s("edit-hook", "Before a value changes",
  ("P:Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "Block.OnBeforeEdit = [", "    };"),
  ["MarkChanged", "BeginEdit("],
  "Marks the entity as changed, so the picture follows, and begins an undo step while the old value is "
  "still there.")

s("begin-edit", "Beginning an undo step",
  ("P:Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp", "void FDetailsSteps::BeginEdit(", None),
  ["Editor.IsPlaying()", "Transactions.Begin", "Transactions.Modify(Entity)"],
  "Records the entity before the change. An edit already in progress is not begun again, so dragging a "
  "slider makes a single step. Edits during play make none.")

s("capture", "Capturing an entity",
  ("E:Authoring/Private/Transactions/MTransactions.cpp", "MTransactions::FEntityState MTransactions::Capture(", None),
  ["bAlive = true", "FPropertyText::Write"],
  "Writes the entity as text, the same as in a scene file. Saving, playing and undo all share this format.")

s("end-edit", "Ending an undo step",
  ("E:Authoring/Private/Transactions/MTransactions.cpp", "void MTransactions::End()", None),
  ["Capture(OpenEntities[Index])", "if (!bChanged)", "Records.Add"],
  "Records the entity again. If nothing changed, the step is dropped. Otherwise it joins the history, and "
  "any undone steps are cleared.")

s("undo-cmd", "The undo command",
  ("P:Editor/Private/MEditorCommands.cpp", ".Id = \"edit.undo\"", 12),
  [".Shortcut", "GetTransactions().Undo()"],
  "Undo is a command like any other.")

s("undo", "Undo",
  ("E:Authoring/Private/Transactions/MTransactions.cpp", "bool MTransactions::Undo()", None),
  ["--DoneCount", "Apply("],
  "Steps back one entry and restores the state from before it. Redo is the same call the other way round. "
  "It also restores deleted entities and removes added ones.")

s("shortcuts", "Shortcuts",
  ("P:Editor/Private/MEditorCommands.cpp", "void MEditor::RunShortcuts()", None),
  ["IsShortcutPressed", "file.saveAll", "RunCommand(Command.Id)"],
  "Each frame, the editor checks the shortcut of every command. Save has a case of its own, since an "
  "untitled scene needs a name first.")

s("write-changes", "Writing only what changed",
  ("E:Authoring/Private/SceneEditing/MSceneDocument.cpp", "TResult<int32> MSceneDocument::WriteChanges()", None),
  ["WriteObjects()", "*Before == Text", "WriteTextFile", "DeleteFile"],
  "Writes each entity as text in memory, compares it with the last save, and touches only the files that "
  "differ. This keeps version control quiet.")

s("write-object", "An entity as text",
  ("E:World/Private/Scenes/Library/FScene.cpp", "FString FScene::WriteObject(", None),
  ["WriteEntity", "WriteOverrides"],
  "A plain entity is written whole. A prefab instance is written as the prefab's id and its changes.")

s("write-props", "Properties as text",
  ("E:Core/Private/Reflection/Library/FPropertyText.cpp", "void FPropertyText::WriteProperties(", 16),
  ["Struct.Properties", "Property.bTransient", "IsEqual("],
  "Writes each property that differs from its default, found through reflection. Transient properties are "
  "skipped.")

s("frame-data", "The world as plain data",
  ("E:Rendering/Private/Rendering/Library/FRenderFrames.cpp", "FRenderFrame FRenderFrames::Build(", None),
  ["AddCamera", "AddLights", "AddSprites"],
  "Copies what drawing needs out of the world into one struct: the camera, the lights and the sprites. "
  "Drawing reads only the copy, so it can later move to a thread of its own.")

s("draw-meshes", "DrawMeshes",
  ("E:Rendering/Private/Rendering/MWorldRenderer.cpp", "void MWorldRenderer::DrawMeshes(", None),
  ["UpdateInstances", "StartScene"],
  "Brings the renderer's list of meshes up to date, then adds the scene to the next picture.")

s("instances", "Sending only what changed",
  ("E:Rendering/Private/Rendering/MWorldRenderer.cpp", "void MWorldRenderer::UpdateInstances(", None),
  ["Tracker.Gather", "SendMesh(Mesh)", "Pending"],
  "Only entities that changed since the last frame are sent, so a still scene costs nothing here. Meshes "
  "that are still loading wait until they are ready.")

s("send-mesh", "Sending one mesh",
  ("E:Rendering/Private/Rendering/MWorldRenderer.cpp", "void MWorldRenderer::SendMesh(", None),
  ["Assets.FindMesh", "RequestMesh", "Pending.Add", "Renderer.SetInstance"],
  "If the mesh is not loaded, it is requested and nothing shows yet. Otherwise it goes to the renderer, "
  "with its place in the world.")

s("instance-set", "The instance list",
  ("E:Rendering/Private/Rendering/MInstanceScene.cpp", "void MInstanceScene::Set(", None),
  ["Primitives[Slot] = Primitive", "MarkChanged", "MarkCaster"],
  "The list of placed meshes, as the GPU sees it. Only changed slots are uploaded, and only the shadows "
  "around a moved object are redrawn.")

s("record-lit", "The passes of a lit scene",
  ("E:Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp", "void MVulkanScene::RecordLit(", None),
  ["FVulkanShadows::Plan", "FVulkanCulling::Record", "FVulkanShadows::Record", "FVulkanMeshPass::Record", "RecordExposure", "RecordBloom"],
  "The order of a lit frame: plan the shadows, cull on the GPU, draw shadows, draw meshes, then exposure "
  "and bloom.")

s("mesh-pass", "The mesh pass",
  ("E:Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp", "// The second pass draws over the first", None),
  ["BeginRendering", "PushConstants", "DrawBatches", "vkCmdEndRendering"],
  "Selects the image to draw into, gives the shader the addresses of its data, and draws everything in a "
  "few batches. The GPU's culling has already chosen what is in them.")

s("shader", "The mesh shader",
  ("E:Rendering/Shaders/Mesh.slang", "FVertexOutput VertexMain(", "return Output;"),
  ["Draw.Primitives[", "PlacePoint", "Transform(Draw.Scene.ViewProjection"],
  "For each vertex: look up its mesh, move it to its place in the world, and project it to the screen. "
  "Shaders reload when their file changes.")

s("jobs", "The worker threads",
  ("E:Core/Private/Jobs/MJobSystem.cpp", "MJobSystem::MJobSystem(", None),
  ["ThreadWorkerIndex = Index", "Wake.wait", "RunBatch(Batch)"],
  "Each worker sleeps until there is work, takes the oldest job and runs it.")

s("mesh-request", "Requesting a mesh",
  ("E:Assets/Private/Assets/MAssetLoader.cpp", "void MAssetLoader::RequestMeshData(", None),
  ["Meshes.Find(Id)", "StartRead("],
  "A request never waits. If the mesh is not loaded, reading begins and the caller carries on without it. "
  "Repeated requests read it once.")

s("mesh-start", "Handing it to a worker",
  ("E:Assets/Private/Assets/MAssetLoader.cpp", "void MAssetLoader::StartRead(", None),
  ["FindSourcePath", "ReadOnWorker", "Jobs->Start"],
  "Turns the id into a file path and gives the reading to a worker thread. The worker writes only to its "
  "own FMeshRead and never touches the loaded meshes.")

s("mesh-worker", "Reading on a worker",
  ("E:Assets/Private/Assets/MAssetLoader.cpp", "void MAssetLoader::ReadOnWorker(", None),
  ["ReadCooked", "FGltfFile::Load"],
  "Reads the cooked copy, a fast version prepared ahead of time. Without one, it reads the original file.")

s("mesh-finish", "Back on the main thread",
  ("E:Assets/Private/Assets/MAssetLoader.cpp", "void MAssetLoader::FinishRead(", None),
  ["Read->Error.IsEmpty()", "Entry.Data ="],
  "Once a frame, the loader collects the finished reads. A failed read is logged, and the version loaded "
  "before it stays.")

s("poll", "Files that change",
  ("E:Assets/Private/Assets/MAssetRegistry.cpp", "void MAssetRegistry::PollChanges()", None),
  ["Watcher->Poll()", "Rescan()", "ChangedAssets.Add"],
  "When a file changes on disk, its asset joins a list of changed ids. Every cache reads the list and drops "
  "its old copy.")

GAME = ["main-game", "run-game"]
EDITOR = ["main-ed", "run-ed"]

ROUTES = [
    ("build", "From source to program", "start", "How a project becomes a game and an editor.",
        "The build finds a project's modules, compiles them, and writes each program's main().",
        ["build-sh", "build-project", "build-module", "engine-module", "engine-project", "lists", "linked",
            "main-ed"]),
    ("boot", "Startup", "start", "Everything up to the first frame.",
        "How a game starts: the window, the project, the interface, then the first scene.",
        GAME + ["desc", "create", "platform", "project", "modules-start", "ui", "run", "start-run", "load-scene",
            "game-start", "frame"]),
    ("modules", "Modules", "start", "How the engine is put together.",
        "The engine is made of modules, and a game is one more. The build lists them, and the application starts them.",
        EDITOR + ["create", "project", "modules-start", "linked", "lists", "macro", "mod-all", "mod-game", "types-list", "mod-physics", "ed-start", "mod-commands"]),
    ("behavior", "Behaviors", "game", "Gameplay code, from C++ to the editor.",
        "A behavior is a C++ class that runs on an entity. Its properties reach the editor and the scene file by themselves.",
        EDITOR + ["create", "project", "modules-start", "mod-all", "mod-game", "types-list", "register-type",
            "camera-h", "describe", "details-blocks", "start-new", "run-group", "camera-cpp"]),
    ("asset-type", "Assets and their editors", "content", "From a file to a window that shows it.",
        "How the engine finds a file, gives it a type, loads it, reloads it, and opens it in the editor.",
        EDITOR + ["create", "project", "rescan", "asset-enum", "asset-table", "importer", "asset-load", "asset-reload", "cb-open", "asset-open", "asset-viewer", "asset-icon", "asset-tab"]),
    ("scene", "Loading a scene", "content", "From text files to a living world.",
        "A scene is a folder of text files, one for each entity.",
        GAME + ["create", "run", "start-run", "load-scene", "object-files", "read-objects", "make-entity", "read-components", "start-new"]),
    ("editor", "The editor", "editor", "How its window comes together.",
        "The editor runs on the same application as the game, and draws its own window inside it.",
        EDITOR + ["desc", "create", "ui", "run", "start-run", "ed-start", "ed-panels", "panel-start", "first-scene",
            "frame", "update", "ed-update", "draw-panels", "ed-view"]),
    ("panel", "Editor panels", "editor", "How one panel is made and drawn.",
        "A panel is a small class that describes itself and draws its content each frame.",
        EDITOR + ["run", "start-run", "ed-start", "ed-panels", "panel-start", "maketabs", "panel-registry", "draw-panels", "panel-draw", "panel-lists"]),
    ("frame", "One frame", "start", "What happens in every frame.",
        "The loop that everything else runs inside.",
        GAME + ["run", "frame", "poll-events", "actions", "fixed", "run-step", "run-group", "update", "render",
            "game-draw", "submit"]),
    ("input", "Input", "game", "From a key press to a moving camera.",
        "Events from the operating system become actions, and game code asks for the actions.",
        GAME + ["run", "frame", "poll-events", "on-key", "actions", "fixed", "run-step", "run-group", "camera-input", "camera-cpp"]),
    ("physics", "Physics", "game", "From a simulation step to a collision event.",
        "Physics is a subsystem that runs inside each fixed step of the world.",
        GAME + ["create", "project", "modules-start", "mod-physics", "phys-sub", "run", "frame", "fixed", "run-step", "phys-step", "phys-take", "phys-write", "phys-events", "gate"]),
    ("play", "Play in the editor", "editor", "What happens between Play and Stop.",
        "Play copies the scene into a second world and runs the game there. Stop throws that world away.",
        EDITOR + ["run", "start-run", "ed-start", "frame", "update", "ed-update", "press-play", "run-command", "play-command", "play", "copy-world", "game-start", "ed-fixed", "ed-view", "render-game", "stop"]),
    ("undo", "Undo", "editor", "From an edit to Ctrl Z.",
        "Undo keeps each changed entity as it was before and after the edit.",
        EDITOR + ["run", "frame", "update", "ed-update", "draw-panels", "details-draw", "edit-hook", "begin-edit",
            "capture", "end-edit", "undo-cmd", "run-command", "undo"]),
    ("save", "Saving", "editor", "From Ctrl S to files on disk.",
        "Only the entities that changed are written, one file each.",
        EDITOR + ["run", "frame", "update", "ed-update", "shortcuts", "write-changes", "write-object", "write-props"]),
    ("mesh", "Rendering a mesh", "picture", "From an entity to pixels.",
        "The path of a mesh: from the world, through the list of instances, to the GPU and its shader.",
        GAME + ["run", "frame", "render", "game-draw", "frame-data", "draw-meshes", "instances", "send-mesh",
            "instance-set", "submit", "record-lit", "mesh-pass", "shader"]),
    ("asset-load", "Background loading", "content", "How files load without a hitch.",
        "Worker threads read the files, and the main thread collects the results.",
        GAME + ["create", "platform", "jobs", "project", "rescan", "run", "frame", "render", "send-mesh", "mesh-request", "mesh-start", "mesh-worker", "mesh-finish", "poll"]),
]

# The map's stations, from top to bottom: name, subtitle, and the routes that leave from it
TRUNK = [
    ("Before main()", "the build", ["build"]),
    ("main()", "the program starts", ["boot"]),
    ("MApplication::Create", "assets, modules, world", ["modules", "behavior", "asset-type"]),
    ("MApplication::Run", "the first scene, the editor", ["scene", "editor", "panel"]),
    ("RunFrame", "again and again", ["frame"]),
    ("Input", "at the start of a frame", ["input"]),
    ("Fixed steps", "60 times a second", ["physics"]),
    ("Update", "once a frame", ["play", "undo", "save"]),
    ("Render", "at the end of a frame", ["mesh", "asset-load"]),
]

# The kinds of route, each with its own color
FAMILIES = {"start": "Engine", "editor": "Editor", "content": "Content", "game": "Gameplay", "picture": "Picture"}
