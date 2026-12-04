# The 3D editor view: a review

Roadmap step 5.8 gave the editor's viewport a perspective view that flies and orbits, move, rotate and scale gizmos in 3D, mesh picking, mesh placement, light and camera badges, and Lit, Unlit and Wireframe modes. This page looks back at it as a tools programmer would: what holds up, what does not, and what to change first.

## What was built

| Part | Where |
| --- | --- |
| Navigation: fly with the right button and W A S D Q E, wheel sets the speed; Alt orbit; middle pan; F frames; the view switch | `MEditorViewCamera`, `FViewportSteps::Navigate`, `FViewport::FocusSelection` |
| Gizmos: axis arrows and boxes, plane squares, the middle, three rings; world or local; snapping; one transaction per drag | `FViewportGizmo` (math and shapes), `FViewport::UpdateGizmo` (the drag) |
| Meshes in edit mode, lit by the scene or a default sun, sky and auto exposure | `FViewportScene::MakeSceneView`, `SViewportPanel::RenderMeshes` |
| Picking: badges, then sprites, then meshes by box and then triangles, then markers | `FViewportSteps::Pick`, `FViewportScene::PickMesh` |
| Placing meshes by double-click and drag; lights from the right-click menu | `FAssetPlacement::PlaceMesh`, `FViewport::BuildContextMenu` |
| Badges for lights and cameras, a selected camera's frustum, a sun's direction, a mesh's box | `FViewport::GetOverlay`, `FViewportScene::AddSelectionLines`, `SViewportPanel::DrawBadge` |
| Tests: projection against the renderer's matrices, framing, flying, orbiting, ray against box, triangle and turned and scaled mesh, gizmo axis, plane and ring math, hit testing | `Editor/Tests/ViewportTests.cpp`, 15 cases |

Moon Miner's editor works as before: a scene without meshes opens on its 2D plane, the flat views pan and zoom as they did, and from above the gizmo shows the same X and Y arrows and the Z ring.

## Scalability

- **Picking is a loop over every mesh.** Each click tests every mesh entity's box, then the triangles of those it meets, nearest first. That is fine for hundreds of meshes and wrong for the thousands 5.5 aims at. It needs a bounding volume tree, and the GPU culling of 5.5 will want one too.
- **The triangles come from reading the glTF file again.** The renderer keeps no positions on the CPU, so the first pick or wireframe of a mesh calls `FGltfFile::Load` on the main thread, which decodes the images too. A large model stalls the editor once. The asset manager should keep the positions and indices it already read.
- **The wireframe is CPU work every frame.** Each edge is projected and drawn as a 2D line, every frame, capped at 20,000 triangles a mesh. It has no depth, so hidden edges show.
- **The overlay walks every entity every frame.** Markers, badges and camera frames come from `Each<FTransformComponent>`. With 10,000 entities this costs a little and draws a lot; a 3D scene wants badges culled by distance.
- **Sprites and meshes are gathered again for each pane**, and sprites again for each pick. Fine for now; a cached frame per world would serve all four panes.

## Ease of use and feel

- Flying and orbiting feel familiar to anyone from the big engines. Fly speed starts at 10 m/s and changes by a quarter a wheel step; it is shown in the hint line while flying. It is not saved between runs.
- **Orbit turns around the point the view was framed on**, which after flying is a point ahead of the eye at the old distance, not what is under the mouse. Orbiting around the picked point or the selection would feel better.
- F frames at once, with no move over a few frames; the jump can lose the user.
- The gizmo keeps one size on the screen and lights the handle under the mouse. Plane squares hide when seen edge-on and arrows when they point at the eye, so from above it looks like the old 2D gizmo. **A rotate drag flips past half a turn**, as the old 2D ring did.
- The hint text beside the axes is faint and hard to read over a bright ground.
- There is no screen-space rotate ring and no "move along the view" ring around the middle; the middle square does move across the view.
- Lighting and Complexity, on the board, are not built: the mesh shader has no debug outputs.

## Hacks and workarounds

Each is a row in the Backlog's shortcuts:

1. Triangles for picking are read from the file again, images too (above).
2. **Unlit is a trick**: no sun, an even 1.2-nit sky and exposure value 0 with PBR Neutral, so the base color comes out. Metals show dark, emission adds.
3. **The grid draws under the meshes only because the meshes go into a second pass**: the renderer draws a pass's 3D scene under the same pass's 2D drawing, so the grid is drawn, a new pass is opened on the same target, then the scene. Sprites, gizmos, badges and the wireframe have no depth at all: sprites always cover meshes.
4. The badges are drawn from circles and lines, as the icon font has no sun, cloud or camera.
5. A camera's frustum assumes a 16:9 picture.
6. Flying holds back the commands' keys through a set of reasons in `MEditor` (`AddShortcutBlock`), because shortcuts run before the panels draw. The block is lifted only when the active pane sees the right button come up.
7. Piloting a camera still works in the flat views only; switching to perspective lets the camera go.

## What helped

- **One source of truth for the viewport** (`FViewportData`) and a library of static functions made it clear where each piece of state lives; new state (hovered handle, flight, pick cache) had an obvious home.
- **Every change is a command.** The gizmo's drag needed no new undo code: begin a transaction at the first move, `property.set` lines at the end. Placing meshes and lights is a few command lines.
- **`FCameraView` already had perspective projection and rays**, so the overlay, picking and gizmo math share one camera. A test checks it against the renderer's matrices, which caught nothing but will catch drift.
- `MWorldRenderer::DrawMeshes` took a hand-made frame, and the game's light and exposure rules moved out of `FRenderFrames::Build` into two small functions both now use.
- The scripted `-Click`, `-Exec` and `-Screenshot` options made it possible to check picking, a gizmo drag with snapping and the history from the command line.

## What got in the way

- **The renderer has no depth-tested lines, points or billboards for tools.** Grid, gizmo, wireframe, badges and selection boxes are all 2D overlays, so none of them sort against meshes. This is the biggest gap between the board and what is possible now.
- **No CPU-side mesh data** (above).
- **`FViewport.cpp` is about 1,850 lines** mixing commands, navigation, the gizmo drag, picking, overlays, menus and documents. It was easy to add to and is getting hard to read. The new code went into `FViewportGizmo` and `FViewportScene` to stop it growing further.
- **`MEditorViewCamera` exposes its state as public variables** (`Yaw`, `Pitch`, `Distance`, `Target`, `PixelsPerCentimeter`), and the library, bookmarks, pilot and tests write them directly. Its rules (pitch limits, distance limits) can be bypassed.
- **Two sources of input.** The mouse comes from the UI layer's canvas and keys from `MInput`; keys reach the shortcuts before the panel can claim them. A panel that can capture the keyboard and mouse (and hide or wrap the cursor while flying) would remove the shortcut block.
- **`-Exec` runs before the first frame**, and the viewport frames a newly opened document on its first frame, so `-Exec="view.top"` is undone. Automation had to click the axis ball instead.
- No frame time is handed to panels; flying measures it from the run clock.

## What to change first

1. **Depth-tested editor primitives in the renderer**: 3D lines, points and screen-facing quads drawn into the scene with depth, an option to draw on top. The grid, gizmo, wireframe, badges, selection boxes and sprites in 3D would all use it, and the second-pass trick goes away.
2. **Keep mesh positions and indices on the CPU, with a bounding volume tree**, in the asset manager, shared by picking, the wireframe and later the physics of 5.7 and the culling of 5.5.
3. **Split `FViewport` and close `MEditorViewCamera`**: navigation, the gizmo drag, picking and the overlay in their own libraries; the camera's state private behind functions that keep its limits.
4. **A panel input capture**: a pane takes the keyboard and mouse while flying or dragging, with the cursor hidden and wrapped, instead of blocking shortcuts by name.
5. **Feel**: orbit around the point under the mouse or the selection, smooth framing, angle summing for rotate drags, saved fly speed, and the Lighting and Complexity modes once the mesh shader has debug outputs.
