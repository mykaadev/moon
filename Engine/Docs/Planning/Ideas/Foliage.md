# Grass and foliage: wind and interaction

**Status: waiting for research, before row G.3 is built.** The owner asked (2026-12-07) to study how a well-known foliage plugin and large commercial games handle wind and interaction before we design ours.

Greenhollow's field needs grass you walk through and cut, flowers, bushes and trees that sway, all at thousands of blades per square meter without a cost that grows with the scene. The research comes first, by a specialist and two contrarians, and ends with a short design for G.3 and a list of its Sandbox scenes and benchmarks.

Questions for the research:

1. Drawing thousands of blades: blades built on the GPU (compute or mesh shaders) against instanced cards, clumps and their levels of detail, how density falls off with distance, and how blades fade into a textured ground far away.
2. Wind: one global wind field (direction, gusts that travel across the field, turbulence), how each plant reads it (vertex shader on blades, pivots or a simple skeleton baked into bushes and trees), and how it ties to Phase 6's wind (6.7).
3. Interaction: how characters, enemies and projectiles bend grass (a moving texture of pushes around the camera, a list of spheres, or a trail that fades), how bent grass recovers, and how grass is cut and grows back.
4. Placement and data: painted density maps and the scatter rules (R.28), what is stored per chunk, streaming as the player moves.
5. Cost and budgets: GPU time per million blades, memory, shadows from grass (none, contact only, or full), and what our two-pass culling (R.64) and LOD by pixel error (R.22) already give us.
6. Views and benchmarks: a view of the wind field and the push texture, a view of blade density and LOD, a Sandbox scene of a large field with a crowd walking through it.

Sources to start from (find the current versions; take techniques, never code):

- Prismatiscape, a foliage and environment plugin for another engine: its documentation and demos on wind and interaction.
- Talks from large commercial games on procedural grass rendering, GPU-generated blades and wind, for example the GDC talk on procedural grass in Ghost of Tsushima.
- Public write-ups on interactive grass with a push or trail texture, and on wind fields shared by all foliage.
