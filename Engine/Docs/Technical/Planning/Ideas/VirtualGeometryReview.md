# Selene (virtual geometry): the contrarian review and the choice

**Status: decided 2026-12-10: the owner picked Option B, the full system. The plan is [Selene](../Selene.md); the correctness points below (B1 to B8) are part of it.** Research done 2026-12-07. The questions are in [VirtualGeometry.md](VirtualGeometry.md), the specialist's report in [VirtualGeometryResearch.md](VirtualGeometryResearch.md).

## The choice

**Option A, grow it from what we have (recommended).** Now, beside the editor pass (about a week): re-measure the performance tables on today's build, and generate levels of detail at import with meshoptimizer when the art has none, so artists never make LODs by hand. With mesh terrain (G.4): Selene as clusters inside our existing cull and draw path (each cluster a section with its own sphere and error pair, 256 to 1024 triangles), with the fixes the review found (visibility bits set with an atomic OR, a test that every cut covers the mesh exactly, a fixed cut for the kept shadow cascade), a `show clusters` view and a Sandbox Clusters scene. The full cluster tree only if that step shows the large-mesh problem matters. One drawing path, no new pipeline.

**Option B, the full system as researched.** VG.1 to VG.7: a separate cluster pipeline, the cluster tree, a GPU tree walk, shadows by cluster, temporal anti-aliasing, a visibility buffer, a compute rasterizer and streaming; about 25 to 36 weeks by the report's guess (the review thinks more), and two drawing paths kept working forever.

Either way: impostors and alpha cards stay for far copies and leaves; grass stays its own system (G.3); temporal anti-aliasing is its own row, driven by foliage.

## The contrarian review

Contrarian review of VirtualGeometryResearch.md ("Selene")

Bottom line: the research is honest about what the system cannot do, but it builds its case for doing it now on an out-of-date benchmark. It also proposes a second drawing path where the existing one could carry most of the value as data. Nothing in the samples needs it before G.4 mesh terrain.

What I checked against the code: `Shaders/Cull.slang` (346 lines), `MVulkanDeviceStartup.cpp`, `ThirdParty.cmake`, `Reference/Performance.md`, and the Roadmap rows R.11, R.22, R.29, R.34, R.62, R.64, R.65, G.3 and G.4. I did not re-fetch the web sources; the points below that rest on them are marked unverified.

---

## A. Simplicity, value and cost

**A1. "Moon's busy scenes are shadow-bound: 12.7 of 17.8 ms" (§5, and the main reason for VG.1).** This number is stale.
- Performance.md labels that table "before the shared mesh pages and the kept far cascade". It also predates per-cascade caster culling and possibly R.22 levels of detail; the LOD row shows the same scene falling from 11.9 to 6.9 ms.
- Current numbers on the same kind of content are small:
  - The Sandbox's 3,750 crates and 1,250 spheres: shadows 0.31 ms, or 0.18 ms with the kept cascade.
  - Outpost's benchmark: `GPU.Shadows` 0.42 ms in a 1.14 ms frame.
- The one heavy shadow case left is Outpost with 10,000 always-moving crates (4.07 ms). Crates are about 12 triangles each, so cluster culling cannot help them. That cost comes from instance count and moving casters.
- **Alternative:** re-measure before anything else. If shadows matter later, R.65 (keep the near cascades too) attacks the real cost and needs no new geometry format.

**A2. "Artists stop making LODs."** Outpost's art has no LODs today (R.29), so there is almost no hand-LOD work to remove. meshoptimizer is not a dependency, and the import has no simplifier; it only reads `_LODn` nodes (`FGltfFile.cpp:114`).
- **Alternative, about one week:** have the import generate `_LOD1.._LODn` with `meshopt_simplifyWithAttributes` when the art has none, and feed them into the existing R.22 path.
- This needs no renderer change, no new views, no new golden images, and no change to the editor or physics.
- For stylized, low-poly meshes this captures about 90% of the "no hand LODs" value.

**A3. Two drawing paths forever.** The report admits this risk but does not cost it.
- VG.1 as written means one indirect draw per frame, a per-triangle cluster table and a new vertex shader. That is a second pipeline.
- Every view mode, frozen culling (R.44), wireframe, the selection drawing, the Instances view, the golden images and the shadow paths would then need a cluster version.
- **Alternative: clusters as data in the path we already have.** A cluster becomes a section with its own local sphere and a `LodError` / `NextLodError` pair.
  - `IsLevelShown` already applies the right test: draw when the allowed error lies between the two values.
  - Culling, both occlusion passes, the cascades, the kept far cascade, indirect-count draws, `show lod`, picking and the golden images all keep working.
  - The catch is that `FSection` is stored per instance per run (16 bytes). Thousands of copies of a dense mesh would multiply sections, so this fits a few unique big meshes: terrain chunks, cliffs, buildings.
  - Use 256 to 1024 triangles per cluster, not 128. The hardware path dislikes tiny draws; Frostbite found 64-triangle clusters overloaded the command processor.
  - A two-level cull (instances first, then their clusters) is only needed when a measured scene asks for it.

**A4. Effort estimates.**
- The report gives 10–14 weeks for VG.1–4 and 25–36 for everything. Bevy took about two years to reach tree culling, still without streaming, and its author burned out.
- The estimates leave out the doubled editor, view and test surface from A3.
- On our track record, VG.1 as a new pipeline is closer to 4–6 weeks with its views and tests.

**A5. Order.** No sample needs this before G.4.
- The Editor pass (Phase 8) and Phase 6 Atmosphere come first.
- Greenhollow is stylized: the report itself says it "gains little".
- Its foliage path (FoliageReview Option A) uses two hand-made levels per clump and no TAA.
- The one real customer is mesh terrain. G.4's own research isn't done yet, and the report could not confirm that Epic draws its mesh terrain in clusters.

**A6. A grain of evidence in favour.** At `r.LodError` 0 and 1, Outpost's start view draws the same 1.85 million triangles. Each terrain chunk is held to its worst error, so whole-object LOD fails on big meshes.
- This is real, but it costs little today: the whole frame is 1.14 ms.
- Smaller terrain chunks, or the clusters-as-sections path from A3, fix it without a new pipeline.

**A7. Prestige steps:**
- **VG.5, the visibility buffer:** it gives up our forward pass and the `Mesh.slang` shading we already tuned, for gains that only appear with triangles of one pixel or less.
- **VG.6, the compute rasterizer:** it needs 64-bit image atomics. We enable `shaderInt64` only, so this is a new device requirement.
- **VG.7, page streaming:** only Phase 7 needs it, and only if bodies are built as cluster graphs.

Treat all three as "never, unless a measured scene asks".

---

## B. Correctness and risk

**B1. "Moon's culling already uses this rule per section" (§1).** Only half true.
- R.22 evaluates the error at the nearest point of the **instance's** sphere. Every level shares that sphere, so the chosen cut is consistent by construction.
- Karis's rule is only crack-free if the following hold:
  - Each group stores one sphere, and every cluster in it is tested against that same sphere.
  - Parent spheres enclose their children's, and parent errors are at least their children's.
  - The child's "my parent's error" and the parent's "my error" are computed from bit-identical data.
- If any of these fails, a region draws both levels (overlap) or neither (holes).
- The `Lod <= 1 → always shown` shortcut in `IsLevelShown` must also be bypassed for cluster meshes.
- **Alternative:** a CPU unit test that walks every cut, at error values sampled across the range, and checks exact coverage. Add a `show lod` per-cluster view before any shipping content uses it.

**B2. Two-pass occlusion.** The report's "simplest fit" (§6) breaks the current shader.
- `IsNewlySeen` does a plain store: `Seen[Section.Primitive] = bOccluded ? 0 : 1`. The out-of-view branch stores 0.
- That is only correct because today every section of a primitive gets the same answer; the comment says so.
- Once clusters carry their own spheres, sections of one instance disagree and the last writer wins, so the visibility bits come out wrong.
- **Fix:** clear `Seen` per frame and set it with an atomic OR. The out-of-view branch must stop writing 0.

**B3. Shadows.**
- The kept far cascade is safe only if its still casters keep a cut that does not depend on the camera. Today it uses one texel of error, so the cut never changes.
- VG.4's "redraw regions by cluster" must keep it that way. A camera-dependent cut would redraw regions every time the camera moves, which cancels R.11 and R.34.
- The cascades drawn each frame use the camera's level. With clusters, the shadow cull has to evaluate the camera's per-cluster error while testing the cascade's frustum. Without that, a mesh's shadow and its visible shape can differ, causing acne at transition seams.
- The report misses both.

**B4. TAA as a prerequisite.** This is overstated. `r.LodError` is already 1 pixel today, with level pops and no TAA.
- A cluster cut at 1 px pops in smaller areas than a whole mesh does, so it is no worse.
- Shimmer comes from dense content: triangles of a pixel or less, which stylized art doesn't have. It does not come from the LOD rule.
- So TAA is not a prerequisite for VG.1–4. It matters only for VG.5–6 and thin foliage.
- TAA brings its own risks:
  - It ghosts on characters and particles, and needs velocity from every path: skinned meshes, wind, part entities.
  - It softens the crisp stylized edges.
  - Moon Miner's orthographic 2D view must be excluded from it.
  - Golden images would depend on history and need converged frames.
  - Jitter leaks into the LOD and occlusion projections.
- **Alternative:** keep AA.1 as its own row driven by foliage. If edges matter, look at SMAA or FXAA first.

**B5. Editor and physics.** These are less at risk than the report implies, if collision keeps using the source mesh.
- Picking and collision read the single CPU copy and its box tree, both unaffected. Keep the cluster graph GPU-only so CPU memory does not double.
- The real exposure is the second path from A3: selection drawing, wireframe (which needs barycentrics in a visibility buffer), and frozen culling.

**B6. Cook.** "Not a risk" is a guess from Zorah.
- Our import measures each level against the full mesh in both directions, and builds a box tree per level. Run per cluster level, that becomes expensive. Use meshoptimizer's own error output instead.
- The cook key must include the builder's version.
- A parallel graph build must produce byte-identical output, or the content-hash cache churns.

**B7. Origin shifts (R.62).** A non-issue as long as clusters stay in mesh-local space. Visibility words are per instance and survive a shift, and the kept cascade already redraws on a shift. Say so rather than leave it unexamined.

**B8. Memory.**
- 70 MB per million source triangles is plausible.
- Shared mesh pages are allocated whole (64 MB), so a cluster format needs its own page layout or must fit the existing one. Clusters as sections (A3) keep the current pages.

**B9. Unverified source reading (I did not re-fetch the PDF).**
- The Ubisoft "<10% of geometry rendering" line may refer to a specific culling stage, not cluster culling overall. Treat it as unverified.
- Treat the "3x faster" figure as "3x faster than Epic's own primitive-shader path, for tiny triangles", not as a general speed-up.

---

## Verdict

- **Keep:**
  - The research and its §4 and §10 answers: impostors and alpha cards stay, and grass stays G.3.
  - meshoptimizer as a pinned single-file dependency.
  - The name Selene, kept for when mesh terrain adopts the system.
- **Cut:**
  - The "shadow-bound" justification.
  - VG.5, VG.6 and VG.7 from the plan, until a measured scene asks for them.
  - AA.1 as a VG prerequisite; it stays a foliage-driven row.
- **Change:**
  - VG.1–2 become clusters as sections in the existing cull and draw path, with 256–1024-triangle clusters and per-cluster spheres. There is no second pipeline.
  - Fix the `Seen` race first (B2).
  - Add the cut-coverage test (B1).
  - The kept cascade's cut stays camera-independent (B3).

## Build order

- **Now (about one week, beside the Editor pass):**
  - Re-measure the Performance.md header table on today's build.
  - Generate LODs automatically at import into `_LODn` via meshoptimizer (helps Outpost R.29 immediately).
- **With G.4's research:**
  - **A spike:** clusters as sections for terrain chunks and big unique meshes, with the atomic OR for `Seen`, per-cluster spheres, `show clusters` / `show lod` and a Sandbox `Clusters` scene.
  - Then the cluster graph (VG.2), only if the spike shows the 1.85 M-triangle problem matters.
- **Later, only on a measured need:**
  - A two-level instance-then-cluster cull, plus the tree of boxes (VG.3), when sections outgrow memory.
  - R.65 near cascades kept, for shadows.
- **Never by default:** the visibility buffer, the compute rasterizer and page streaming. Reopen them only for Phase 7 bodies, after G.4 shows clusters win.

Read-only review; nothing was edited or committed.