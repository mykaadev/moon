# Structure assets

Sizes are X × Y × Z in meters, in Blender axes: Z is up, and the front is toward -Y.

## Catalog

| Asset | Size | Triangles | Draws | Images |
| --- | --- | --- | --- | --- |
| Habitat | 13.7 × 9.8 × 10.6 | 16,908 | 32 | 9 |
| Hangar | 18.1 × 17.7 × 6.9 | 7,598 | 21 | 9 |
| SolarArray | 12.3 × 3.6 × 2.9 | 4,412 | 8 | 6 |
| CommsDish | 3.1 × 2.7 × 7.4 | 5,814 | 21 | 6 |
| LandingPad | 22.1 × 23.4 × 1.6 | 5,570 | 11 | 6 |
| LightMast | 3.2 × 2.6 × 8.1 | 4,294 | 13 | 3 |

The images are in sets of 3: base color, roughness and metal, and normals. The base color images are 1024 × 1024.

Each asset also has `_LOD1` and `_LOD2` nodes, with one half and one quarter of the triangles.

## Dimensions

| Asset | Part | Size |
| --- | --- | --- |
| Habitat | Hull | 12.8 m long, 6.4 m wide, top at 7.8 m |
| Habitat | Antenna | Top at 10.6 m |
| Hangar | Inside | 10.4 m wide, 5.6 m high, 14 m deep |
| Hangar | Door | More than 3 m of space on each side of a 3 m rover |
| SolarArray | 5 panels | 2.0 × 3.2 m each, at 35° |
| CommsDish | Dish | 3 m |
| CommsDish | Mast | 4.6 m |
| LandingPad | Flat top | 20 m wide, 0.25 m high |
| LandingPad | Foot | 21.8 m wide |
| LightMast | Lamp head | At 7.3 m |

The sign and the approach lights of the landing pad are in front of it.

## Collision

| Asset | Shapes |
| --- | --- |
| Habitat | Hull, vestibule, landing, stairs, legs, and the space below |
| Hangar | 10 arch slabs, walls, floor, back wall, apron, door jambs, berms, and the equipment inside |
| SolarArray | One wedge from the panels to the ground, and the combiner box |
| CommsDish | Foot, mast and cabinet |
| LandingPad | One low hull with a slope at its edge, and the junction box |
| LightMast | Cabinet, jacks, mast and lamp head |

## Parts that move

| Asset | Part | Moves |
| --- | --- | --- |
| Habitat | `PART_Hatch` | Turns on its hinge |
| CommsDish | `PART_Mount`: turntable, yoke and beacon | Turns on the axis of the mast, at 4.6 m |
| CommsDish | `PART_Dish`: reflector, feed and counterweight | Tilts on the axle at 5.65 m. It is a child of `PART_Mount` |

## Lights

| Asset | Lights |
| --- | --- |
| Hangar | 4 lights of 3,200 cd that point down, and a door flood of 8,000 cd |
| LightMast | 1 spot of 120,000 cd for the 6 floods |

## Materials

The number after a glow material is its emission.

| Asset | Materials |
| --- | --- |
| Habitat | `M_HabHullWhite`, `M_HabPanelWhite`, `M_HabTrim`, `M_HabRib`, `M_HabBlanket`, `M_HabStructure`, `M_HabBareMetal`, `M_HabFoilGold`, `M_HabSafetyOrange`, `M_HabHazard`, `M_HabGrate`, `M_HabRubber`, `M_HabRadiator`, `M_HabWindowGlow` (6), `M_HabLampGlow` (16), `M_HabBeaconGlow` (10) |
| Hangar | `M_HangarShell`, `M_HangarRib`, `M_HangarTrim`, `M_HangarHazard`, `M_HangarConcrete`, `M_HangarFloor`, `M_HangarLining`, `M_HangarInnerFrame`, `M_HangarEquipment`, `M_HangarSafetyOrange`, `M_HangarRubber`, `M_HangarBerm`, `M_HangarLampGlow` (12), `M_HangarBeaconGlow` (8), `M_HangarWindowGlow` (5), `M_HangarSignGlow` (5) |
| SolarArray | `M_SolarCells`, `M_SolarFrame`, `M_SolarBacksheet`, `M_SolarSteel`, `M_SolarCabinet`, `M_SolarSafetyOrange`, `M_SolarRubber`, `M_SolarLedGlow` (6) |
| CommsDish | `M_CommsDishWhite`, `M_CommsPaint`, `M_CommsSteel`, `M_CommsConcrete`, `M_CommsCabinet`, `M_CommsSafetyOrange`, `M_CommsFoilGold`, `M_CommsBareMetal`, `M_CommsRubber`, `M_CommsLedGlow` (6), `M_CommsBeaconGlow` (12) |
| LandingPad | `M_PadSurface`, `M_PadEdge`, `M_PadSteel`, `M_PadBollard`, `M_PadCabinet`, `M_PadSafetyOrange`, `M_PadEdgeLightGlow` (12), `M_PadApproachGlow` (16) |
| LightMast | `M_MastBody`, `M_MastPaint`, `M_MastSteel`, `M_MastHousing`, `M_MastCells`, `M_MastRubber`, `M_MastLampGlow` (20), `M_MastBeaconGlow` (12) |
