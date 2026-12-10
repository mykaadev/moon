"""The words of the source tour: its stops, its routes and the map. Tour.py adds the code.

A stop is s(id, title, source, highlights, text, unreal, body):
  source      (file, start, end): the excerpt runs from the first line with the text start to the next line with
              the text end, or for end lines, or, when end is None, to the closing brace at the start of a line
  highlights  each line of the excerpt with one of these texts is marked
  unreal      what the stop is in Unreal
  body        a list of steps, for a stop without code

A route is (id, title, family, subtitle, summary, stops, try).
"""
APP='E:Application/Private/Application/MApplication.cpp';ED='P:Editor/Private/MEditor.cpp';EC='P:Editor/Private/MEditorCommands.cpp'
PH='E:Physics3D/Private/Physics3D/MPhysics3D.cpp';SC='E:World/Private/Scenes/Library/FScene.cpp';ST='E:World/Private/Scenes/Library/FSceneText.cpp'
RR='E:Rendering/Private/Rendering/';WS='E:World/Private/World/MWorldSteps.cpp';DS='P:Editor/Private/DetailsPanel/Library/FDetailsSteps.cpp'
TR='E:Authoring/Private/Transactions/MTransactions.cpp';SD='E:Authoring/Private/SceneEditing/MSceneDocument.cpp';AR='E:Assets/Private/Assets/MAssetRegistry.cpp'
AL='E:Assets/Private/Assets/MAssetLoader.cpp';CM='C:EngineModule.cmake';IN='E:Input/Private/Input/MInput.cpp'
S={}
def s(id,title,src,hi,text,ue='',body=None): S[id]=dict(title=title,src=src,hi=hi,text=text,ue=ue,body=body)

# ---- start
s('main-ed','main(), for the editor',('C:Templates/EditorMain.cpp.in','int main',4),['RunEditorProgram'],
 "Nobody wrote this main() by hand. It is a template. When you build, CMake copies it into the project's Intermediate folder and puts the project's name where @ENGINE_PROJECT_NAME@ is. So OutpostEditor is this one line, plus Outpost's code linked in.",
 "The launch module's WinMain or main, which you also never edit.")
s('main-game','main(), for the game',('C:Templates/GameMain.cpp.in','int main',4),['RunGameProgram'],
 "The same trick as the editor, with one word changed. CreateGame is a function your game provides; it makes your game's class. Handing it to the engine is how the engine gets to call your code without knowing its name.",
 "IMPLEMENT_PRIMARY_GAME_MODULE: the macro that tells the engine which game is linked in.")
s('run-ed','RunEditorProgram',('P:Editor/Private/EditorProgram.cpp','int RunEditorProgram(',None),['bDrawWorld = false','bLoadStartupScene = false','MApplication::Create','MEditor Editor','Run(Editor)'],
 "It fills in a description (title, window size, what to open), makes the application, and runs it with an MEditor. Two switches make it an editor: the application does not draw the world itself, and does not load the first scene. The editor does both.\n\nThis is the key idea of the whole engine: the editor and the game run the same MApplication. Only the client passed to Run differs.",
 "FEngineLoop running UEditorEngine in place of UGameEngine.")
s('run-game','RunGameProgram',('P:Game/Private/GameProgram.cpp','int RunGameProgram(',None),['MakeProjectApplicationDesc','MApplication::Create','CreateGameFunction();','Run(*Game)'],
 "Four steps: read the project file into a description, make the application, make your game, run. Compare it with RunEditorProgram: same steps, different client.",
 "FEngineLoop: PreInit, Init, then Tick until exit.")
s('desc','The description of a run',('P:Game/Private/GameProgram.cpp','TResult<FApplicationDesc> MakeProjectApplicationDesc',None),['FProjects::LoadDescriptor','ContentDirectory =','StartupScene =','FApplicationCommandLine::Apply'],
 "Finds Outpost.project and turns it into plain settings: where Content is, which scene opens first, where saves go. Command-line arguments go on top last, so they win.",
 "Reading the .uproject file, plus FCommandLine.")
s('create','MApplication::Create',(APP,'TResult<TUniquePtr<MApplication>> MApplication::Create(',None),['StartPlatform','StartProject','StartUI'],
 "Startup has three parts in a fixed order: the machine (window, graphics, threads), the project (assets, modules, world), and the interface. Anything that fails stops here with a message.\n\nENGINE_RETURN_IF_ERROR means: if that call failed, return its error from this function.",
 "FEngineLoop::Init together with UEngine::Init.")
s('platform','StartPlatform: window, graphics, threads',(APP,'TResult<void> MApplication::StartPlatform()',None),['MWindow::Create','MRenderer::Create','MJobSystem>'],
 "Opens the window, starts Vulkan on it, and starts the worker threads. Vulkan and window code live below these two classes and are not mentioned above them.",
 "FSlateApplication's window, the RHI starting, and the task graph.")
s('project','StartProject: everything the project has',(APP,'TResult<void> MApplication::StartProject()',None),['MAssetRegistry::Create','WatchFiles','StartModules();','ResetWorld();'],
 "The order matters. Assets are listed first, then modules register their types, and only then is the world made, because a world must know every type that can go in it.",
 "The asset registry scan, module loading, then creating the first UWorld.")
s('modules-start','StartModules',(APP,'void MApplication::StartModules()',None),['CreateLinked','RegisterAllTypes','StartupAll'],
 "Three lines do the work: get a list of modules, let each one register its types, then start each one. FModuleContext is the bag of engine services a module may use at startup: assets, audio, jobs and so on. The interface is not in the bag, because it does not exist yet.",
 "FModuleManager loading modules at their loading phase.")
s('ui','StartUI',(APP,'TResult<void> MApplication::StartUI()',None),['MUIContext::Create','SDeveloperTools::Create'],
 "Starts the interface: fonts, style, saved panel layouts, and the developer panels. Shipping builds leave the developer panels out.",
 "Slate starting up. Here it is drawn with ImGui underneath.")
s('run','MApplication::Run',(APP,'int32 MApplication::Run(',None),['StartRun(Client)','while','RunFrame(Client)'],
 "The whole life of the program: start, repeat frames until someone asks to exit, shut down. The client is MEditor or your game.",
 "The while loop in GuardedMain that calls EngineTick.")
s('start-run','StartRun',(APP,'void MApplication::StartRun(',None),['bLoadStartupScene','Client.OnStart(*this)'],
 "Loads the first scene, then calls the client's OnStart. In a game, that scene is already in the world when your OnStart runs. In the editor this scene load is switched off, so the editor opens it itself.",
 "LoadMap, then GameInstance::Init.")
s('frame','RunFrame: one frame',(APP,'void MApplication::RunFrame(',None),['PollEvents(','UpdateActions(','RunFixedSteps(Client','UpdateFrame(Client','RenderFrame(Client','Renderer->EndFrame'],
 "If you read one function in the engine, read this one. Every frame does the same six things: read the keyboard and mouse, turn them into actions, run the fixed steps, update, draw, show the picture. The rest is special cases for benchmarks and a minimized window.",
 "FEngineLoop::Tick.")
s('fixed','RunFixedSteps',(APP,'void MApplication::RunFixedSteps(',None),['TakeFixedSteps','Client.OnFixedUpdate','GameWorld->FixedUpdate'],
 "Physics and rules run 60 times a second whatever the frame rate. So a slow frame may run this loop twice, and a fast one not at all. First the client, then the world.",
 "Async physics tick at a fixed rate. In Unreal this is opt-in; here it is the normal way.")
s('update','UpdateFrame',(APP,'void MApplication::UpdateFrame(',None),['Client.OnUpdate','GameWorld->Update'],
 "The once-per-frame update, for things that should look smooth: cameras, animation, menus. The client goes first, so the editor's panels are drawn from inside Client.OnUpdate.",
 "The normal Tick.")
s('render','RenderFrame',(APP,'void MApplication::RenderFrame(',None),['PollChanges','Desc.bDrawWorld','DrawWorld(Client)','Client.OnRender(*Renderer)','RenderUI'],
 "Picks up changed files, then draws. Here is the bDrawWorld switch again: a game lets the application draw the world; the editor draws it itself inside its viewport. The interface always goes on last.",
 "UGameViewportClient::Draw, then Slate on top.")
s('run-step','MWorld::RunStep',(WS,'void MWorld::RunStep(',None),['StartNew();','PrePhysics','ETickGroup::Physics','PostPhysics','ETickGroup::Late','ApplyPendingDestroys'],
 "The order of one step of the world. New things start, then four groups run in a row: before physics, physics, after physics, late. Between them the world works out where children of moved entities are. Destroyed entities go at the very end, so nothing disappears while others still use it.",
 "Tick groups: TG_PrePhysics, TG_DuringPhysics, TG_PostPhysics, TG_PostUpdateWork.")
s('start-new','StartNew: setup calls',(WS,'void MWorld::StartNew()',None),['Behavior.OnSetup();','Behavior.OnStart();'],
 "New behaviors start in rounds. Every new behavior gets OnSetup before any of them gets OnStart. So in OnStart you can safely look at other entities, as they are all set up.",
 "PostInitializeComponents on everything, then BeginPlay on everything.")
s('run-group','RunGroup: who ticks',(WS,'void MWorld::RunGroup(',None),['ForEachSubsystem(Run, Group)','Behavior.OnFixedUpdate','Behavior.OnUpdate'],
 "Within a group, subsystems run first, then behaviors in the order they were added. A behavior is skipped if it is off or its entity is inactive. This loop is what calls your OnUpdate.",
 "The tick task manager calling each actor and component's Tick.")

# ---- modules
s('linked','CreateLinked: the module list',('E:World/Public/Modules/MModule.h','Makes one of each module','ShutdownAll('),['CreateLinked()'],
 "This is the module registry: a plain function that makes each module, in order. The build writes its body, one line per module, so there is nothing to register at run time and no module can be missing by accident. The order is dependencies first, so your game comes last.\n\nOnly modules with startup code are in it. Many modules are just code and need no entry.",
 "FModuleManager. The difference: Unreal loads modules by name while running; here they are all linked in at build time.")
s('lists','Who writes that list',(CM,'function(_engine_write_module_lists)','endfunction()'),['_engine_order_module','CreateModule${Module}','file(WRITE'],
 "CMake does, when you build. For each program it walks the modules that program links, puts them in dependency order, keeps the ones with a startup file, and writes the C++ you just saw as text.",
 "UnrealBuildTool reading your Build.cs files.")
s('macro','IMPLEMENT_MODULE',('E:World/Public/Modules/MModule.h','#define IMPLEMENT_MODULE',2),['MakeUnique<ModuleClass>'],
 "The macro at the end of every module file. It makes the function CreateModulePhysics3D() and the like, which the generated list calls. The name comes from the build: a file called M<Name>Module.cpp is compiled with ENGINE_MODULE_NAME=<Name>.",
 "IMPLEMENT_MODULE. Same name, same job.")
s('mod-all','MModule: the two passes',('E:World/Private/Modules/MModule.cpp','void MModule::RegisterAllTypes','FLog::Info'),['RegisterTypes(Types)','Startup(Context)'],
 "Two separate loops, on purpose. All types of all modules are registered before any module starts, so a module's Startup can rely on every type being known.",
 "Splitting StartupModule in two: first the UCLASSes register, then your startup code runs.")
s('mod-outpost','A game module',('O:Source/Outpost/Private/MOutpostModule.cpp','class MOutpostModule','IMPLEMENT_MODULE'),['FOutpostTypes::Register','IMPLEMENT_MODULE'],
 "Outpost's module in full. It only registers types. This is the smallest useful module you can write.",
 "Your project's primary game module class.")
s('types-outpost','The list of the game’s types',('O:Source/Outpost/Private/FOutpostTypes.cpp','void FOutpostTypes::Register',None),['MDishSweep'],
 "Every component and behavior of the game, one line each. A type that is missing here does not show in the editor's Add menu, and scenes that use it load without it, with a warning. When something you made does not appear, check this list first.",
 "Unreal has no such list: UCLASS() registers itself through generated code. Here you add the line.")
s('register-type','Register<T>()',('E:World/Public/Components/MComponentRegistry.h','void Register()',22),['GetStruct<ComponentType>','TIsDerivedFrom<ComponentType, MBehavior>','.Find = &FindOn'],
 "Stores, for one type, how to find it on an entity, add it and remove it. Later code can then say add the component called StaticMesh without knowing the C++ type. That is all the editor and the scene loader need. Behaviors get their own versions, since an entity can have several.",
 "The UClass of a component, boiled down to three function pointers and a list of properties.")
s('mod-physics','An engine module',('E:Physics3D/Private/MPhysics3DModule.cpp','class MPhysics3DModule','IMPLEMENT_MODULE'),['RegisterTypes','Startup(','IMPLEMENT_MODULE'],
 "3D physics plugs into the engine the same way your game does. RegisterTypes adds its components; Startup adds its subsystem. Nothing in the world's code mentions physics.",
 "A plugin's module class.")
s('mod-commands','A module’s last hook: commands',(EC,'void MEditor::RegisterCommands()',None),['GetModules()','Module->RegisterCommands'],
 "Only in the editor (and the command-line tool): after the editor registers its own commands, each module may add some. They then show in the command palette and can have shortcuts.",
 "An editor module adding to TCommands and the level editor toolbar.")

# ---- editor
s('ed-start','MEditor::OnStart',(ED,'void MEditor::OnStart(',None),['MakeDocument()','MCommands>','CreatePanels();','RegisterCommands();','OpenFirstScene();'],
 "The editor puts itself together: a document (the open scene and its undo history), the command list, the panels, then the first scene. Almost everything you can click in the editor starts from one of these lines.",
 "UEditorEngine::Init and the level editor module opening its tabs.")
s('ed-panels','CreatePanels',(ED,'void MEditor::CreatePanels()',None),['SViewportPanel','SOutlinerPanel','SDetailsPanel','Panel->Start()'],
 "One line per panel. If you want to know where a window of the editor lives in code, find it here and open that class.",
 "FLevelEditorModule registering its tab spawners.")
s('panel-start','SEditorPanel::Start',('P:Editor/Private/Common/UI/SEditorPanel.cpp','void SEditorPanel::Start()',None),['MakeTabs()','Panels.Register'],
 "The base class of every panel. It asks the panel what tabs it has and hands each one to the panel registry. Stop, its opposite, takes them out again.",
 "RegisterNomadTabSpawner.")
s('maketabs','MakeTabs: a panel describes itself',('P:Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp','TArray<FUIPanelDesc> SProblemsPanel::MakeTabs()',None),['.Id =','.Title','.DefaultDock','.Draw'],
 "The Problems panel, the simplest to copy from. An id, a title, an icon, where it docks at first, and a function that draws it. That is a complete panel.",
 "FTabSpawnerEntry with its display name, icon and OnSpawnTab.")
s('panel-registry','The panel registry',('E:UI/Private/UI/MUIPanelRegistry.cpp','void MUIPanelRegistry::Register(',None),['IsSavedIn(SavedOpen)','Panels.Add'],
 "A list of panels, each open or closed. If you closed a panel last time, it stays closed; that memory is checked as the panel registers.",
 "FGlobalTabmanager.")
s('draw-panels','Drawing the panels',('E:UI/Private/UI/MUIContextPanels.cpp','void MUIContext::DrawPanels()',None),['DockSpaceOverViewport','DrawPanel(List[Index])'],
 "Once a frame, every open panel is drawn. DrawPanel opens the window and calls the panel's Draw function. Nothing is kept between frames: the panel describes its whole content again, each frame. That is why panels have no widgets to update or refresh.",
 "The opposite of Slate, which builds a widget tree once and keeps it. Closer to Slate's OnPaint, or to an Editor Utility that rebuilds every tick.")
s('panel-draw','A panel’s Draw',('P:Editor/Private/ProblemsPanel/UI/SProblemsPanel.cpp','void SProblemsPanel::Draw()',None),['FProblems::GetViews','if (SUI::Button','FProblems::Select'],
 "A button and its click are the same line: SUI::Button draws it and returns true in the frame it is pressed. Notice the split too. The S class only draws; every decision is in FProblems, a library. All editor panels are built in these two halves.",
 "Slate's SButton with OnClicked, without the delegate.")
s('panel-lists','Where the menu finds it',('P:Editor/Private/MainWindow/Library/FMainWindow.cpp','static constexpr FStringView WorkPanels',9),['WorkPanels','UnlistedPanels'],
 "Easy to miss: the Window menu groups panels by these lists. A new panel that is in none of them turns up under Window, Debug.",
 "The workspace menu group of a tab spawner.")
s('panel-check','Checklist: your own panel',None,[],
 "The steps, in order. For a panel about your game rather than the editor, there is a shorter way: in your game's OnStart, call Application.GetUI().GetPanels().Register({...}), as MOutpostGame does.",'',
 body=["Make a folder in Programs/Editor/Private named after the panel, with UI and Library inside.","Copy SProblemsPanel.h and .cpp into UI. Rename the class, and change the id and title in MakeTabs.","Put what the panel works out, and what its buttons do, in an F library in the Library folder.","Add one AddPanel line in MEditor::CreatePanels.","Add its id to WorkPanels or UnlistedPanels in FMainWindow.cpp.","Build the editor: Engine/Build.sh --project Projects/Outpost --target OutpostEditor"])
s('first-scene','OpenFirstScene',('P:Editor/Private/MEditorProject.cpp','void MEditor::OpenFirstScene()',None),['GetStartupScene','GetSceneDocument().Open(File)'],
 "Finds the project's startup scene and opens it into the edit world. With no scene, you get an empty untitled one.",
 "The Editor Startup Map setting.")
s('ed-update','MEditor::OnUpdate',(ED,'void MEditor::OnUpdate(',None),['RunShortcuts();','Toolbar->Draw();','Game->OnUpdate','EditUpdate'],
 "The editor's own tick: check shortcuts, notice changed files, draw the toolbar. While you play, it passes the tick on to the game.",
 "UEditorEngine::Tick.")
s('ed-view','The viewport draws a world',('P:Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp','void SViewportPanel::RenderPane(',None),['SetRenderTarget(Pane.Picture','RenderGame(','RenderEditView('],
 "The viewport draws into a picture, which the panel then shows like any image. Here is the fork: if a game is playing it shows the game through the game's camera; otherwise it shows the edit world through yours. Ejecting simply makes this choose the second.",
 "FLevelEditorViewportClient::Draw, with a render target.")

# ---- play
s('press-play','You press Play',('P:Editor/Private/MainWindow/Library/FMainWindow.cpp','void FMainWindow::PressPlay(',None),['play.start'],
 "The button does not start the game. It runs a command by name. Alt P, the command palette and scripts run that same command, so there is only one way in.",
 "FPlayWorldCommands and its UI command list.")
s('run-command','MCommands::Run',('E:Authoring/Private/Commands/MCommands.cpp','TResult<FCommandResult> MCommands::Run(FStringView Id, const',None),['Find(Id)','CanRun()','MScopedTransaction','Function(Arguments)'],
 "Every action in the editor goes through here. It checks the inputs, checks the command may run now, and runs it. If the command says it is undoable, it is wrapped in an undo step, so most commands get undo for free.",
 "FUICommandList::ExecuteAction, with a built-in FScopedTransaction.")
s('play-command','The play.start command',(EC,'.Id = "play.start"',21),['.Id =','.Shortcut','Play(bSimulate'],
 "A command is data: an id, a title, a shortcut, its inputs, and the function to run. To find what any menu item does, search MEditorCommands.cpp for its id.",
 "UI_COMMAND plus MapAction in one place.")
s('play','MEditor::Play',(ED,'void MEditor::Play(',None),['CopyIntoPlayWorld','Game = CreateGame();','Game->OnStart'],
 "Three moves. Copy the scene into a second world, make the game with the function that came all the way from main(), and start it. From now on the editor has a Game, and that is the only thing that playing means.",
 "UEditorEngine::PlayInEditor and CreateInnerProcessPIEGameInstance.")
s('copy-world','Copying the world',(ED,'void MEditor::CopyIntoPlayWorld(',None),['ResetWorld()','WriteObject','ReadObjects'],
 "How do you copy a world safely? Write every entity out as text, exactly as if saving, and read the text into an empty world, exactly as if loading. No file is involved. It is why pressing Stop always gives you back your scene: the edit world was never touched.",
 "UWorld::DuplicateWorldForPIE, which uses the same idea: serialize and read back.")
s('game-start','Your game starts',('O:Source/Outpost/Private/Game/MOutpostGame.cpp','void MOutpostGame::OnStart(',None),['SetUp(Application)','bReady = true'],
 "Now it is your code. Outpost's OnStart cannot tell whether it runs in the editor or on its own. The first scene is already in the world either way.",
 "GameMode's InitGame and StartPlay.")
s('ed-fixed','Who ticks the game while you play',(ED,'void MEditor::OnFixedUpdate(',None),['IsWorldSteppingNow()','Game->OnFixedUpdate'],
 "The application still calls the editor, and the editor passes it on. Pause works by telling the application to stop stepping the world, so this if becomes false. The Step button lets it be true exactly once.",
 "UEditorEngine::Tick ticking PlayWorld, and bDebugPauseExecution.")
s('render-game','Drawing the game in the viewport',('P:Editor/Private/ViewportPanel/UI/SViewportPanelRendering.cpp','void SViewportPanel::RenderGame(',None),['FGameDrawing::Draw'],
 "FGameDrawing::Draw is the same function a standalone game uses. That is why the game looks the same in both places.",
 "UGameViewportClient drawing inside the level viewport.")
s('stop','MEditor::Stop',(ED,'void MEditor::Stop()',None),['Game->OnShutdown','ResetWorld();','Game.Reset();'],
 "The reverse order: end the game, throw its world away, then destroy the game object. The game must outlive its world because behaviors may still use it as they shut down. Swapping these lines is a classic crash.",
 "UEditorEngine::EndPlayMap.")

# ---- assets
s('rescan','How assets are found',(AR,'TResult<void> MAssetRegistry::Rescan()',None),['ListFiles(ContentDirectory','IsMetaPath','Entries.Add'],
 "Walk the Content folder and read every .meta file. A .meta file sits next to each asset and holds two things: its id and its type. Everything refers to assets by that id, so you can rename or move a file freely.",
 "The asset registry scan. The id plays the part of the package path, without needing redirectors.")
s('asset-enum','Step 1: name the type',('E:Assets/Public/Assets/AssetsTypes.h','enum class EAssetType',14),['Mesh,'],
 "All asset types are one list in code. A new type is a new entry at the end.",
 "A new UObject subclass. Here it is only a name at this point.")
s('asset-table','Step 2: say which files it is',('E:Assets/Private/Assets/Library/FAssetTypes.cpp','static constexpr FAssetTypeInfo AssetTypes[]','static_assert(std::size'),['"Flipbook"','static_assert'],
 "The type's name and its file extensions. The static_assert below the table stops the build if you add to the enum and forget the row, so you cannot get this step wrong.",
 "UFactory's SupportedClass and its Formats list.")
s('importer','How a file becomes an asset',('E:Authoring/Private/AssetImport/Library/FAssetImporter.cpp','TResult<int32> FAssetImporter::ImportNewFiles','return Created'),['FromFileExtension','FAssetId::New()','FAssetMetaFile::Save'],
 "Nothing to change here. It is why step 2 is enough: any file in Content with a known extension and no .meta file gets one, with a fresh id. Drop in a file while the editor is open and it appears.",
 "UFactory and auto-reimport. Your file is not converted into a .uasset; it stays as it is.")
s('asset-load','Step 3: load it',('E:World/Private/Flipbooks/MFlipbookLibrary.cpp','const FFlipbook* MFlipbookLibrary::Find(',None),['Flipbooks.Find(Id)','Assets.LoadText','FFlipbooks::Parse'],
 "The best example to copy. A library keeps what it has read; the first time someone asks for an id, it reads the file's text and turns it into a struct. A file that cannot be read is remembered as bad, so the error is logged once and not every frame.",
 "A UObject loading through its Serialize. Here loading is ordinary code you can step through.")
s('asset-reload','Step 4: reload it when it changes',('E:World/Private/Flipbooks/MFlipbookLibrary.cpp','void MFlipbookLibrary::ForgetChanged()',None),['GetChangedAssets','Flipbooks.Remove'],
 "Hot reload in three lines: forget what changed, and the next Find reads it again. RenderFrame calls this each frame, so your library needs its own call there.",
 "Reimport on change.")
s('cb-open','You double-click the asset',('P:Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp','FRunResult FContentBrowserSteps::OpenAsset(',None),['asset.open'],
 "The Content Browser knows nothing about editors. It runs the command asset.open with the asset's id.",
 "UAssetEditorSubsystem::OpenEditorForAsset.")
s('asset-open','Step 5: choose the editor',(EC,'.Id = "asset.open"','    });'),['Entry->Type != EAssetType::Scene','asset.view','prefab.edit'],
 "Here is where each type finds its editor, and it is a plain if. Prefabs run prefab.edit. Scenes run scene.open. Everything else runs asset.view, the shared Asset Viewer. For your own editor, add a branch that runs your command.",
 "IAssetTypeActions::OpenAssetEditor, or UAssetDefinition. Unreal asks a registry; moon has this if.")
s('asset-viewer','What you get for free',('P:Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp','TResult<FCommandResult> FAssetViewer::Open(',None),['Viewable[]','Data.Asset =','MakePreview','FocusPanel'],
 "The shared Asset Viewer: name, size, what uses it. Add your type to the Viewable list and it opens here. Types can have extras, as meshes do with a small preview world of their own.",
 "FSimpleAssetEditor, the plain property window.")
s('asset-icon','Step 6: its colour and icon',('P:Editor/Private/Common/Library/FAssetThumbnails.cpp','FColor FAssetThumbnails::GetTypeColor(','EUIIcon FAssetThumbnails::GetTypeIcon('),['case EAssetType::Mesh'],
 "How the tile looks in the Content Browser. The icon comes from a twin of this function right below it.",
 "GetTypeColor on the asset type actions, and the class thumbnail.")
s('asset-tab','Step 7: an editor of its own',('P:Editor/Private/Common/UI/SEditorPanel.cpp','void SEditorPanel::Start()',None),['MakeTabs()'],
 "An asset editor is just a panel plus a command that opens it. Make the panel as in the route A new editor panel; give it a command such as myasset.edit that stores the asset's id and focuses the panel; then point asset.open at it.",
 "FAssetEditorToolkit. There is no such base class here.")
s('asset-check','Checklist: a new asset type',None,[],
 "Be aware: moon has no asset-type registry. In Unreal you would write one class and register it; here a new type touches about ten places by hand. The build catches a missing row in the table. The rest it may only warn about, or not notice at all. If you plan to add several types, building that registry first would be time well spent.",'',
 body=["AssetsTypes.h: add it to EAssetType.","FAssetTypes.cpp: add its row (name and extensions).","A library that loads it. Copy MFlipbookLibrary.","MApplication: own the library, and call ForgetChanged in RenderFrame.","FContentBrowserSteps.h: add it to ContentTypes, so the browser can filter by it.","FContentBrowserSteps.cpp: add it to GetTone and Describe.","FAssetThumbnails.cpp: its colour and icon.","FAssetViewer.cpp: add it to Viewable.","Optional, for its own editor: a panel, a command, and a branch in asset.open.","Optional, to drag it into a scene: FAssetPlacement.cpp."])
s('mesh-request','Asking for a mesh',(AL,'void MAssetLoader::RequestMeshData(',None),['Meshes.Find(Id)','StartRead('],
 "Asking never waits. If the mesh is not here yet, reading starts and the caller carries on without it. Ask twice and it is still read once.",
 "FStreamableManager::RequestAsyncLoad.")
s('mesh-start','Handing it to a worker',(AL,'void MAssetLoader::StartRead(',None),['FindSourcePath','ReadOnWorker','Jobs->Start'],
 "The id becomes a file path, and the reading becomes a job for a worker thread. The rule that keeps this safe: the worker writes only into its own FMeshRead. It never touches the list of loaded meshes.",
 "An FAsyncTask with its own result object.")
s('jobs','The worker threads',('E:Core/Private/Jobs/MJobSystem.cpp','MJobSystem::MJobSystem(',None),['ThreadWorkerIndex = Index','Wake.wait','RunBatch(Batch)'],
 "Each worker is a thread that loops forever: sleep until there is work, take the oldest piece, run it.",
 "The task graph's worker threads, or UE::Tasks.")
s('mesh-worker','On the worker: reading',(AL,'void MAssetLoader::ReadOnWorker(',None),['ReadCooked','FGltfFile::Load'],
 "First it looks for a cooked copy, a fast version made ahead of time. Without one, it reads the original .glb file.",
 "Reading the derived data cache, and building the data when it is not there.")
s('mesh-finish','Back on the main thread',(AL,'void MAssetLoader::FinishRead(',None),['Read->Error.IsEmpty()','Entry.Data ='],
 "Once a frame the loader checks for finished jobs and takes their results here. A read that fails is logged, and keeps what was loaded before.",
 "The completion delegate on the game thread.")
s('poll','When a file changes on disk',(AR,'void MAssetRegistry::PollChanges()',None),['Watcher->Poll()','Rescan()','ChangedAssets.Add'],
 "Save a texture in your image editor and the game picks it up. Each frame, changed files become a list of changed asset ids. Every cache reads the list and drops what it has.",
 "FDirectoryWatcher and auto-reimport.")

# ---- scenes
s('load-scene','LoadScene',(APP,'TResult<int32> MApplication::LoadScene(',None),['FindSourcePath','FScene::Load'],
 "An asset id comes in, a file path comes out, and FScene::Load fills the world.",
 "UEngine::LoadMap.")
s('scene-file','What a saved entity looks like',('O:Content/Scenes/Outpost/Objects/12fa9199-989b-57c9-9675-2b5b165acea8.toml','[Object]',17),['[Components.StaticMesh]','[Components.Collider3D]'],
 "One entity is one text file. This is a light mast. Each [Components.X] table is one component, and only values that differ from the default are written. The long ids are the entity itself and the mesh it shows.",
 "One File Per Actor, but in text you can read and compare.")
s('object-files','Reading the files',(SC,'TResult<TArray<FString>> FScene::ReadObjectFiles(',None),['GetObjectsDirectory','ReadTextFile'],
 "The .scene file itself is nearly empty. The entities are in the Objects folder beside it, one file each; here they are read into memory as text.",
 "Finding the actors in the __ExternalActors__ folder.")
s('read-objects','Text to entities, in two passes',(SC,'TResult<TArray<MEntity>> FScene::ReadObjects(',None),['ReadEntities','SetParent','RefreshTransforms'],
 "First all entities are made, then they are attached to their parents. Two passes, because a child's file may be read before its parent's. Play in the editor enters the same function.",
 "Loading all actors, then fixing up attachment.")
s('make-entity','One entity, or a whole prefab',(ST,'MEntity FSceneText::MakeEntity(',None),['Prefabs->Instantiate','World.CreateEntity'],
 "If the object names a prefab, the whole prefab is made first and this entity's own changes go on top. Otherwise it is a new, empty entity.",
 "Spawning a Blueprint instance, then applying its per-instance overrides.")
s('read-components','Text to components',(ST,'TResult<void> FSceneText::ReadComponents(',None),['FindOrAddPart','FPropertyText::Read','is skipped'],
 "Here registration pays off. The text StaticMesh is looked up in the registry, which adds that component; then each line is written to the property of that name. An unknown name is skipped with a warning, so a renamed component loses its data quietly. Watch the log.",
 "FLinkerLoad and tagged property serialization.")

# ---- behavior
s('dish-h','A behavior, in full',('O:Source/Outpost/Public/Comms/MDishSweep.h','class MDishSweep','float TiltPeriod'),['final : public MBehavior','OnStart()','OnUpdate(','MPROPERTY(EditAnywhere, Category("Pan"), ClampMin(0.0f)'],
 "A dish that sweeps the sky. Derive from MBehavior, override what you need, and mark with MPROPERTY what should show in Details and be saved. There is no generated header and no macro in the class body.",
 "A UActorComponent with UPROPERTY(EditAnywhere).")
s('dish-cpp','What it does each frame',('O:Source/Outpost/Private/Comms/MDishSweep.cpp','void MDishSweep::OnUpdate(',None),['Edit<FTransformComponent>()'],
 "Ordinary code. The one thing to learn is Edit. Use Get to read a component and Edit to change it: Edit tells the engine it changed. Change it another way and the picture or the physics may not notice.",
 "TickComponent. Edit is like MarkRenderStateDirty, built into the access.")
s('describe','How MPROPERTY works',('E:Core/Public/Reflection/Library/FReflection.h','template for (constexpr std::meta::info Member','Property.Category ='),['template for','annotations_of_with_type','DescribeValue','identifier_of(Member)'],
 "This loop runs inside the compiler. It walks the members of your class, keeps those marked MPROPERTY, and records each one's name, type and category. It is the strangest code in the engine and you do not need to be able to write it. Know only that it replaces a code generator.\n\nIt uses C++26 reflection, which is why the engine needs a very new compiler.",
 "UnrealHeaderTool and the .generated.h files.")
s('details-blocks','Details builds itself',(DS,'    // One block for each component, then','AddEditHooks(Data'),['Types.GetParts(Entity)','.Struct = Type.Struct','.Component = Part.Object','AddEditHooks'],
 "For each component on the selected entity, one block: what it is called, the list of its properties, and the address of its data. The property grid then draws a field per property. Nobody wrote a Details layout for your behavior, or for any other.",
 "FPropertyEditorModule making a default details view.")

# ---- rendering
s('game-draw','FGameDrawing::Draw',('E:Application/Private/Application/Library/FGameDrawing.cpp','FRenderFrame FGameDrawing::Draw(',None),['FRenderFrames::Build','DrawMeshes(World, Frame)','DrawSprites','Client.OnRender(Renderer)'],
 "The drawing order of a game: the 3D meshes, then the sprites, then whatever the game draws itself. Used both by the standalone game and by the editor's viewport.",
 "FSceneRenderer::Render, seen from very far away.")
s('frame-data','The world becomes plain data',(RR+'Library/FRenderFrames.cpp','FRenderFrame FRenderFrames::Build(',None),['AddCamera','AddLights','AddSprites'],
 "Before drawing, what matters is copied out of the world into one struct: where the camera is, the lights, the sprites. Drawing then reads only the copy. It costs little now, and lets drawing move to its own thread later.",
 "The scene proxies and FSceneView: the render thread's copy of the game's state.")
s('draw-meshes','DrawMeshes',(RR+'MWorldRenderer.cpp','void MWorldRenderer::DrawMeshes(',None),['UpdateInstances','StartScene'],
 "This does not draw yet. It brings the renderer's list of meshes up to date, then says: the next picture contains this scene.",
 "FScene::UpdateAllPrimitiveSceneInfos, then BeginRenderingViewFamily.")
s('instances','Only what changed',(RR+'MWorldRenderer.cpp','void MWorldRenderer::UpdateInstances(',None),['Tracker.Gather','SendMesh(Mesh)','Pending'],
 "The heart of why it is fast. The tracker gives only the entities that changed since last frame. A scene of ten thousand rocks standing still sends nothing. Meshes still loading wait in Pending and join when they are ready.",
 "Dirty primitives and the GPU Scene.")
s('send-mesh','Sending one mesh',(RR+'MWorldRenderer.cpp','void MWorldRenderer::SendMesh(',None),['Assets.FindMesh','RequestMesh','Pending.Add','Renderer.SetInstance'],
 "If the mesh is not loaded, ask for it and show nothing yet. If it is, give it to the renderer: this mesh, at this place.",
 "CreateSceneProxy and adding the primitive to the scene.")
s('instance-set','Into the GPU’s list',(RR+'MInstanceScene.cpp','void MInstanceScene::Set(',None),['Primitives[Slot] = Primitive','MarkChanged','MarkCaster'],
 "The list of all placed meshes, as the graphics card will see it. Marking a slot changed means only that slot is uploaded. MarkCaster does the same for shadows, so a moved object redraws only its own patch of shadow.",
 "GPU Scene, with virtual shadow map invalidation.")
s('submit','Submit: the frame goes to the GPU',(RR+'Vulkan/MVulkanFrames.cpp','void MVulkanFrames::Submit(','SubmitCommands(Slot)'),['vkBeginCommandBuffer','RecordPasses','RecordUI','vkEndCommandBuffer','SubmitCommands'],
 "Here Vulkan begins. The processor does not draw; it writes a list of orders (a command buffer) and hands it over. Functions called Record-something are writing orders, and nothing they ask for has happened yet when they return.",
 "The RHI thread executing a command list.")
s('record-lit','The order of a lit scene',(RR+'Vulkan/MVulkanScene.cpp','void MVulkanScene::RecordLit(',None),['FVulkanShadows::Plan','FVulkanCulling::Record','FVulkanShadows::Record','FVulkanMeshPass::Record','RecordExposure','RecordBloom'],
 "The renderer's table of contents: plan the shadows, let the GPU drop what is out of sight, draw shadows, draw meshes, then exposure and bloom. Each line is a file with that name, so this is the place to start from when you want to study one effect.",
 "FDeferredShadingSceneRenderer::Render. This one is forward rather than deferred.")
s('mesh-pass','Drawing the meshes',(RR+'Vulkan/Library/FVulkanMeshPass.cpp','// The second pass draws over the first',None),['BeginRendering','PushConstants','DrawBatches','vkCmdEndRendering'],
 "Choose the image to draw into, pass the shader the addresses of the data it needs, and draw everything in a few batches. The GPU decides for itself which meshes are in them, from the culling a moment ago.",
 "The base pass, with instanced indirect draws.")
s('shader','The shader',('E:Rendering/Shaders/Mesh.slang','FVertexOutput VertexMain(','return Output;'),['Draw.Primitives[','PlacePoint','Transform(Draw.Scene.ViewProjection'],
 "The end of the road. For each corner of each triangle: look up which mesh this is, move the corner to its place in the world, and project it onto the screen. FragmentMain further down then lights each pixel. Edit the file while the game runs and it reloads.",
 "The base pass vertex shader in HLSL. Slang is nearly the same language.")

# ---- input
s('poll-events','Reading the events',(IN,'bool MInput::PollEvents(',None),['SDL_PollEvent','UI.ProcessEvent','!SUI::WantsKeyboard()','OnKeyEvent'],
 "Every key press and mouse move since last frame. The interface sees each one first. If you are typing in a text box, the key goes no further, and W does not drive the rover.",
 "FSlateApplication processing messages, with Slate first and PlayerController after.")
s('on-key','Remembering the key',(IN,'void MInput::OnKeyEvent(',None),['Current.Keys'],
 "A key is remembered as up or down, and nothing else. The state of the last frame is kept too, so pressed just now means down now and up before.",
 "UPlayerInput's KeyStateMap.")
s('input-file','The input asset',('O:Content/Input/Outpost.input','[Contexts.Drive]',14),['[Contexts.Drive]','Throttle','Keyboard.S'],
 "Which keys do what, in a text file. A context is a group that is on or off: Drive is on while you drive, off in photo mode. W and the right trigger both feed Throttle; S feeds it backwards.",
 "Input Mapping Context and Input Actions.")
s('actions','Keys become actions',('E:Input/Private/Input/MInputActions.cpp','void MInputActions::Update(',None),['GetReadOrder()','ReadBinding','UpdateBinding','FinishAction'],
 "Once a frame, every active context is read, most important first. A context can consume a key so those below never see it, which is how a menu stops the rover moving.",
 "UEnhancedPlayerInput::EvaluateInputDelegates, with priorities and consume input.")
s('rover-input','The rover asks',('O:Source/Outpost/Private/Rover/MRoverController.cpp','void MRoverController::OnFixedUpdate(',None),['GetAxis(ThrottleAction)','Drive(FixedDeltaTime)'],
 "Nothing calls the rover when you press W. It asks, each fixed step, how far the throttle is down. It never mentions W, so the same line works with a gamepad.",
 "Polling an action's value, in place of BindAction.")
s('rover-drive','From throttle to wheels',('O:Source/Outpost/Private/Rover/MRoverController.cpp','void MRoverController::Drive(',None),['Controls.Throttle','WheelSpeed = TopSpeed','SetWheels('],
 "Game rules: forward drives, back brakes first and then reverses. SetWheels writes a motor speed into each wheel's component. The physics reads it a moment later in the same step, as behaviors run before physics.",
 "A Chaos vehicle movement component's input.")

# ---- physics
s('phys-sub','Physics joins the world',(PH,'void MPhysics3D::RegisterSubsystem(',None),['RegisterSubsystem<MPhysics3D>','ETickGroup::Physics','.UsedWith'],
 "Two things to see. It runs in the Physics group. And UsedWith means a world without a single body or collider never makes a physics simulation at all.",
 "A UWorldSubsystem with ShouldCreateSubsystem.")
s('phys-step','One physics step',(PH,'void MPhysics3D::OnFixedUpdate(',None),['TakeFromEntities','b3World_Step','WriteToEntities','FireEvents'],
 "Take, step, write back, tell. The entities are copied into Box3D, Box3D simulates, the results are copied out, and those who asked hear about collisions. All of physics is this function.",
 "FPhysScene's start frame and end frame.")
s('phys-take','In: only what changed',(PH,'void MPhysics3D::TakeFromEntities(',None),['WatchChanges','TakeChanges','TakeEntity(Entity'],
 "The same idea as the renderer: the world keeps a list of entities whose components changed, and physics takes that list. Here is what Edit, rather than Get, is for: it puts the entity on the list.",
 "Dirty transforms pushed to Chaos.")
s('phys-write','Out: where things ended up',(PH,'void MPhysics3D::WriteBody(',None),['SetIfChanged','Velocity'],
 "Box3D's answer goes back into the entity's transform and velocity. SetIfChanged means a body at rest bothers nobody.",
 "Syncing the component's transform from the physics body.")
s('phys-events','Telling who touched what',('E:Physics3D/Private/Physics3D/MPhysics3DEvents.cpp','void MPhysics3D::FireEvents(',None),['FireTouchBegin(World, Contact.A','FireTouchEnd'],
 "Both sides of a collision are told, after the whole simulation is done. So it is safe to destroy or move things in your answer.",
 "Dispatching OnComponentHit and BeginOverlap.")
s('bay','Your code hears it',('O:Source/Outpost/Private/Delivery/MDeliveryBay.cpp','void MDeliveryBay::OnSetup()',26),['OnTouchBegin.Add','Delivery->Deliver','Mesh->Tint'],
 "The delivery bay signs up for touches in OnSetup. When a crate touches it, it counts the crate and paints it.",
 "OnComponentBeginOverlap.AddDynamic.")

# ---- undo/save
s('details-draw','Details draws the fields',('P:Editor/Private/DetailsPanel/UI/SDetailsPanel.cpp','void SDetailsPanel::DrawComponents(',18),['SPropertyGrid::Draw','OnBeforeEdit','AfterEdit'],
 "One property grid for each component. The last argument matters here: OnBeforeEdit is a function the grid must call just before it changes a value.",
 "IDetailsView with FNotifyHook.")
s('edit-hook','Just before the value changes',(DS,'Block.OnBeforeEdit = [','    };'),['MarkChanged','BeginEdit('],
 "Two jobs. Tell the world this entity changed, so the picture follows. And begin an undo step while the old value is still there.",
 "NotifyPreChange.")
s('begin-edit','Beginning the undo step',(DS,'void FDetailsSteps::BeginEdit(',None),['Editor.IsPlaying()','Transactions.Begin','Transactions.Modify(Entity)'],
 "Modify means: I am about to change this, take a copy. Note the first if. An edit that is already going on is not begun again, so dragging a slider for two seconds is one undo step and not a hundred. Edits during play make none.",
 "FScopedTransaction and Modify(). Same words, same meaning.")
s('capture','What the copy is',(TR,'MTransactions::FEntityState MTransactions::Capture(',None),['bAlive = true','FPropertyText::Write'],
 "The entity as text, component by component, the same text as in a scene file. That is the third use of this one trick: saving, playing and undo all write entities as text.",
 "FTransaction's FObjectRecord, which keeps serialized bytes.")
s('end-edit','You let go of the slider',(TR,'void MTransactions::End()',None),['Capture(OpenEntities[Index])','if (!bChanged)','Records.Add'],
 "A second copy is taken. If before and after are the same, the step is thrown away. Otherwise it joins the history. SetNum(DoneCount) just above is why redo disappears once you do something new.",
 "Ending a transaction: UTransBuffer::End.")
s('undo-cmd','You press Ctrl Z',(EC,'.Id = "edit.undo"',12),['.Shortcut','GetTransactions().Undo()'],
 "A command like any other.",
 "The Undo command in the global editor command list.")
s('undo','Undo',(TR,'bool MTransactions::Undo()',None),['--DoneCount','Apply('],
 "Step back one, and put the before copy where the after copy is. Redo is the same call with the two swapped. Apply also brings back entities you deleted and removes ones you made.",
 "UTransBuffer::Undo.")
s('shortcuts','You press Ctrl S',(EC,'void MEditor::RunShortcuts()',None),['IsShortcutPressed','file.saveAll','RunCommand(Command.Id)'],
 "Each frame the editor goes through all commands to see whether one's keys are down. Save has a special case, as an untitled scene must ask for a name first.",
 "FUICommandList::ProcessCommandBindings.")
s('write-changes','Writing only what changed',(SD,'TResult<int32> MSceneDocument::WriteChanges()',None),['WriteObjects()','*Before == Text','WriteTextFile','DeleteFile'],
 "Write every entity as text in memory, compare with what was last saved, and touch only the files that differ. Move one rock and one file changes, which keeps version control quiet.",
 "Saving dirty packages, per actor.")
s('write-object','An entity as text',(SC,'FString FScene::WriteObject(',None),['WriteEntity','WriteOverrides'],
 "Two cases. A plain entity is written whole. A prefab instance is written as the prefab's name plus what you changed on it.",
 "Serializing an actor against its Blueprint's defaults.")
s('write-props','Values as text',('E:Core/Private/Reflection/Library/FPropertyText.cpp','void FPropertyText::WriteProperties(',16),['Struct.Properties','Property.bTransient','IsEqual('],
 "Reflection again: go through the properties and write each one that differs from its default. Transient ones are skipped. This is why your new MPROPERTY is saved without you doing anything.",
 "Delta serialization against the class default object.")

# ---- build
s('build-sh','Build.sh',('Engine/Build.sh','# Configure only the first time',15),['cmake -S','cmake --build'],
 "The one command that builds everything. It finds the .project file, sets up CMake if that has not been done, and builds. With --run it starts the program after.\n\nEngine/Build.sh --project Projects/Outpost --run",
 "Build.sh and RunUBT, under the Build button.")
s('build-project','The project’s file',('O:CMakeLists.txt','include("${ENGINE_DIR}','engine_project(Outpost)'),['engine_project(Outpost)'],
 "CMake is the tool that works out what to compile. A project's whole build setup is this one call.",
 "Outpost.Target.cs.")
s('build-module','A module’s file',('O:Source/Outpost/CMakeLists.txt','engine_module(',4),['PUBLIC_DEPS'],
 "A module's name and the modules it uses. If you include a header and the compiler cannot find it, this list is the first place to look.",
 "Outpost.Build.cs. PUBLIC_DEPS is PublicDependencyModuleNames.")
s('engine-module','What engine_module does',(CM,'function(engine_module Name)','set_property(GLOBAL APPEND PROPERTY ENGINE_STARTUP_MODULES'),['file(GLOB_RECURSE Sources','add_library(${Name} STATIC','M${Name}Module.cpp'],
 "Collects every file under Public and Private, compiles them into one library, and checks for a startup file. Files are found by looking, so adding a .cpp needs no edit anywhere.",
 "UnrealBuildTool building one module.")
s('engine-project','What engine_project does',(CM,'function(engine_project Name)','_engine_add_module_list(${Name}Game)'),['file(GLOB ModuleFiles','GameMain.cpp.in','add_executable(${Name}Game'],
 "Finds the game's modules, fills in the main() template, and links it all into one program. A little further down it does the same for the editor. So Outpost's game and editor are the same modules with a different main().",
 "UnrealBuildTool linking the Game and Editor targets.")

# ==== routes: id,title,family,sub,summary,stops,try
G=['main-game','run-game'];D=['main-ed','run-ed']
ROUTES=[
('build','From Build.sh to a program','start','What the build does, and where main() comes from.',"There is no main() in your project because the build makes it. This route is what happens before main().",
 ['build-sh','build-project','build-module','engine-module','engine-project','lists','linked','main-ed'],
 "Open Projects/Outpost/Intermediate/Development/Generated and read the files there. They are the real main() and the real module list."),
('boot','The game’s first frame','start','Everything that starts, in order.',"Start here if you are new. It is the trunk that every other route leaves from.",
 G+['desc','create','platform','project','modules-start','ui','run','start-run','load-scene','game-start','frame'],
 "Put a breakpoint on the while in MApplication::Run and start the game in the debugger. The call stack is this route."),
('modules','The module registry','start','How modules are found, listed and started.',"moon's modules are listed by the build, not found at run time. You follow main() to the list, then see who wrote it.",
 D+['create','project','modules-start','linked','lists','macro','mod-all','mod-outpost','types-outpost','mod-physics','ed-start','mod-commands'],
 "Run the game and look in the log for Started the modules. Then add a Startup override to MOutpostModule that logs a line."),
('behavior','A new behavior','game','Write one, see it in Details, watch it run.',"How a C++ class you write ends up in the Add menu, gets editable fields, and ticks.",
 D+['create','project','modules-start','mod-all','mod-outpost','types-outpost','register-type','dish-h','describe','details-blocks','start-new','run-group','dish-cpp'],
 "Add a float MPROPERTY to MDishSweep, build, and find it in Details. Then use it in OnUpdate."),
('asset-type','A new asset type and its editor','content','From a file in Content to a window that edits it.',"The asset system is simple but spread out. This is the tour of every place a new type touches, with a checklist at the end.",
 D+['create','project','rescan','asset-enum','asset-table','importer','asset-load','asset-reload','cb-open','asset-open','asset-viewer','asset-icon','asset-tab','asset-check'],
 "Search all of Engine/Source for EAssetType::Flipbook. Each hit is a place that knows about that type; compare with the checklist."),
('scene','From a scene file to entities','content','Text on disk becomes a living world.',"A scene is a folder of text files. You follow one from the project's settings to entities that tick.",
 G+['create','run','start-run','load-scene','scene-file','object-files','read-objects','make-entity','read-components','start-new'],
 "Open that light mast file in a text editor, change EmissiveScale, and save with the editor running. The scene reloads."),
('editor','The editor’s window and panels','editor','From main() to the window you work in.',"The editor is a client of the same application as the game. Here it puts itself together.",
 D+['desc','create','ui','run','start-run','ed-start','ed-panels','panel-start','first-scene','frame','update','ed-update','draw-panels','ed-view'],
 "Comment out one AddPanel line that nothing else uses, such as SHistoryPanel, and build. Then put it back."),
('panel','A new editor panel','editor','Make your own window in the editor.',"A panel is one small class. This is where it plugs in and how it draws.",
 D+['run','start-run','ed-start','ed-panels','panel-start','maketabs','panel-registry','draw-panels','panel-draw','panel-lists','panel-check'],
 "Copy the Problems panel under a new name and make it show the number of entities in the scene."),
('frame','One frame','start','Everything that happens sixty times a second.',"The loop that everything lives in.",
 G+['run','frame','poll-events','actions','fixed','run-step','run-group','update','render','game-draw','submit'],
 "Set a breakpoint in MDishSweep::OnUpdate and read the call stack from the bottom up. You should recognise every line."),
('input','From a key press to a moving rover','game','W on the keyboard turns the wheels.',"From the operating system's key event to your game's code.",
 G+['run','frame','poll-events','on-key','input-file','actions','fixed','run-step','rover-input','rover-drive'],
 "Add a binding to the Throttle action in Outpost.input, such as Keyboard.I, and drive with it. No build needed; just start the game again."),
('physics','Physics, and hearing a collision','game','How bodies move and your code finds out.',"Physics is a subsystem like any other. It plugs in at startup and runs inside each fixed step.",
 G+['create','project','modules-start','mod-physics','phys-sub','run','frame','fixed','run-step','phys-step','phys-take','phys-write','phys-events','bay'],
 "Put a breakpoint in MDeliveryBay::OnTouchBegin and push a crate into the hangar. Walk up the call stack to RunFixedSteps."),
('play','Play In Editor','editor','What really happens when you press Play, and Stop.',"Playing is a second world, filled by copying the first one as text, and a game object. Stop throws both away.",
 D+['run','start-run','ed-start','frame','update','ed-update','press-play','run-command','play-command','play','copy-world','game-start','ed-fixed','ed-view','render-game','stop'],
 "Put a breakpoint in MEditor::CopyIntoPlayWorld, press Play, and look at one of the strings in Objects. It is a scene file that was never saved."),
('undo','An edit in Details, and undo','editor','From dragging a slider to Ctrl Z.',"Undo keeps a copy of the entity from before and after. You follow one edit both ways.",
 D+['run','frame','update','ed-update','draw-panels','details-draw','edit-hook','begin-edit','capture','end-edit','undo-cmd','run-command','undo'],
 "Open the History panel, drag a value, and watch one line appear as you let go of the mouse, not before."),
('save','Saving a scene','editor','Ctrl S to files on disk.',"Only the entities that changed are written, one file each.",
 D+['run','frame','update','ed-update','shortcuts','write-changes','write-object','write-props','scene-file'],
 "Move one entity, save, and run git status. One file in the scene's Objects folder should have changed."),
('mesh','A mesh on the screen','picture','From an entity to a lit triangle.',"The longest route. The first half is ordinary engine code; from Submit on, it is Vulkan, and you can stop there with a clear conscience.",
 G+['run','frame','render','game-draw','frame-data','draw-meshes','instances','send-mesh','instance-set','submit','record-lit','mesh-pass','shader'],
 "With the game running, open Mesh.slang and change the last line of FragmentMain to return float4(1, 0, 1, 1). Save and watch. Then undo it."),
('asset-load','Loading an asset in the background','content','How files load without a hitch.',"Workers read, the main thread collects. You follow one mesh from being asked for to being ready.",
 G+['create','platform','jobs','project','rescan','run','frame','render','send-mesh','mesh-request','mesh-start','mesh-worker','mesh-finish','poll'],
 "Put one breakpoint in ReadOnWorker and one in FinishRead. The debugger's thread list shows they stop on different threads."),
]
# trunk junctions: label, sub, routes
TRUNK=[("Before main()","the build",['build']),("main()","the program starts",['boot']),
("MApplication::Create","assets, modules, world",['modules','behavior','asset-type']),
("MApplication::Run","the first scene, the editor",['scene','editor','panel']),
("RunFrame","again and again",['frame']),("Input","at the start of a frame",['input']),("Fixed steps","60 times a second",['physics']),
("Update","once a frame",['play','undo','save']),("Render","at the end of a frame",['mesh','asset-load'])]
FAM={'start':'Engine','editor':'Editor','content':'Content','game':'Gameplay','picture':'Picture'}
UE=[("MApplication","FEngineLoop and UEngine","Owns the window, the world and the loop"),("MEditor","UEditorEngine","Runs as a client of MApplication"),("MGame","GameMode and GameInstance in one","Your game's top class"),("MWorld","UWorld","All entities, and the order they tick"),("MEntity","AActor, but only a handle","Has no code of its own"),("F…Component","Component, data only","The engine reads it"),("MBehavior","UActorComponent with logic","Where your gameplay goes"),("MSubsystem","UWorldSubsystem or UGameInstanceSubsystem","One of a kind"),("Scene, Prefab","Level, Blueprint actor","Saved as text files"),("MPROPERTY","UPROPERTY","Shown in Details, and saved"),("MModule","IModuleInterface","Registers types at startup"),("engine_module(…)","Build.cs","In a CMakeLists.txt"),("SUI::","Slate","Drawn again every frame"),("TResult<T>","no direct match","A value, or an error message")]
