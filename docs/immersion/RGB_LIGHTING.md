# Advanced RGB lighting

**Status: proposal, not implemented by this documentation.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. All proposed identifiers and numbers are design contracts subject to implementation and tests; do not use new JSON keys in playable mods until enabled by the engine.

## Goal and non-goals

True colored illumination of map tiles and sprites, not simply colored ASCII symbols or light-source sprites. Start visual-only; scalar brightness, transparency, visibility, monster perception, stealth, power use, flashing schedule and day/night intensity unchanged. Neutral fallback for legacy and mods. Respect line of sight, different z-levels, smoke/floors/doors and off-screen memory; do not tint UI, unseen tiles or reveal entities. Do not introduce experimental wounds or other unrelated mechanics. RGB toggle (proposed `IMM_RGB_LIGHTING`); default off while experimental, on once parity and performance tests pass. Color-strength slider can be independent of accessibility/night vision.

## Verified baseline integration points

- [src/level_cache.h:33](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/level_cache.h#L33) stores four-quadrant scalar light and [src/level_cache.h:37](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/level_cache.h#L37) source buffer. [src/lightmap.cpp:443](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/lightmap.cpp#L443) generates per-z light, reuses bulk emitter optimization, builds sunlight and character sources. [src/lightmap.cpp:71](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/lightmap.cpp#L71) recurses into transparent item pockets and distinguishes circular/arc lighting; preserve occlusion. [src/item_factory.cpp:435](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/item_factory.cpp#L435) derives item emission from LIGHT flags; [src/itype.h:1525](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/itype.h#L1525) stores unsigned scalar. Character intensity aggregate [src/character.cpp:6007](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/character.cpp#L6007) needs source-color handling (wielded, worn, active, enchanted sources), not tinting all characters by a single hardcoded hue.
- Terrain/furniture scalar [src/mapdata.h:534](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/mapdata.h#L534), fields [src/field_type.h:117](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/field_type.h#L117), creature luminance and active vehicle sources within [src/lightmap.cpp:553](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/lightmap.cpp#L553). Vehicle intensity uses [src/veh_type.h:446](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/veh_type.h#L446) and cone flags; [src/vehicle.cpp:5357](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/vehicle.cpp#L5357) selects active lights. Overlapping headlights currently aggregate cone intensity; choose color-weighted contribution while preserving scalar.
- Existing `data/json/vehicleparts/lights.json` defines `light_blue` and `light_red` from abstract `light_emergency`, with blue/red symbol colors, EVENTURN/ODDTURN flags, CIRCLE_LIGHT and bonus 500; `data/json/vehicles/emergency.json` already installs both in policecar, policecar_k9, policesuv, policesuv_k9, police_k9tpt. Verified [src/lightmap.cpp:616](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/lightmap.cpp#L616) handles alternating turns. **Do not assume symbol color is emitted RGB**, or change intensity to achieve tint. Existing light description says lights draw attention rather than illuminate area; preserve baseline gameplay while calibrating cosmetic bloom so appearance is restrained.
- [src/cata_tiles.cpp:1330](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/cata_tiles.cpp#L1330) draw, [src/cata_tiles.cpp:433](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/cata_tiles.cpp#L433) atlas filters and [src/cata_tiles.cpp:2247](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/cata_tiles.cpp#L2247) sprite dispatch. Add tint at normal map tile draw path with saved/restored SDL texture modulation, respecting night vision/overlays and avoiding atlas duplication. Existing display-light overlay is a debug view, not RGB propagation. 
- No experimental implementation backport verified in this audit; if pursuing one, identify exact upstream commit chain and dependency diff, cherry-pick only RGB changes where compatible, reimplement narrow pieces if not clean. No broad merges.

## Proposed schema and algorithm

Optional `light_rgb: [r,g,b]` (integers 0..255, neutral [255,255,255]) for actual emitting item types, vehicle parts, terrain, furniture, field intensity, monsters/effects where supported. Explicit inheritance, no use of display `color`, validate length/range, optionally warn for color on nonemitters; migrate legacy flag emitters without touching brightness. Example proposed vehicle part override: `"light_rgb": [255,45,45]`. Unknown field is NOT currently valid. Support daylight tint as renderer ambient input, not a blanket item color. Extensible but do not bundle dynamic flickering beyond existing turn flags until baseline works.
- Maintain existing scalar lightmap as authority. In a parallel cached chroma layer share geometry/occlusion/falloff and ray visits; accumulate color weighted by existing light contribution in linear-light space, normalize against ambient and scalar brightness, clamp/convert sRGB on rendering. Neighboring colored sources blend rather than overwrite; red+blue overlap magenta, white washes out. Preserve directional and four-quadrant occlusion; don't multiply all terrain by a source ignoring geometry.
- Invalidate on position/rotation/on-off/field or geometry change, z-level shift and active source parity. Reuse bulk source coalescing for compatible chroma to avoid multiplying fire cost. No per-frame source scan, no per-sprite texture allocation, no RGB cache serialization, memory bounded by reality bubble. If toggle off, skip all RGB allocation/calculation. Render fixed neutral when absent, special vision policy explicit.

## Retroactive vanilla pass (palette suggestions, adjust visually)

| Actual emitting class | initial RGB |
| --- | --- |
| fire/campfire | [255,166,72] |
| candle | [255,199,125] |
| oil lantern | [255,210,154] |
| incandescent torch | [255,239,190] |
| LED flashlight/headlamp | [219,236,255] |
| fluorescent lamp | [222,242,226] |
| ordinary vehicle headlights | [255,244,225] or sourced cool white |
| police red / blue | [255,45,45] / [66,115,255] |
| glow stick | color-specific only |
| emergency strip | muted red, only identified emitter |
| moonlight / dawn / sunset | subtle cool/warm ambient, brightness unchanged |
| unusual alien technology | explicit lore-compatible tint, avoid blanket purple |

Audit actual IDs and copy-from inheritance in data/json/items, furniture_and_terrain, fields, vehicleparts and optional mods; annotate known emitters only, leave unspecified ones neutral. Do not create light from non-emitting displays, turned-off bulbs, dark terrain or cosmetic neon signs. Police existing vehicles should work immediately when activated (no new prototype). Preserve powered state and item drains.

## Verification

Day/night and indoor/outdoor neutral screenshot parity (toggle off exact), existing scalar light tests and NPC visibility, colors of wielded/dropped/bagged flashlight, vehicle rotation cones and red/blue alternation, closed/open opaque doors, glass, smoke, stairs and multiple z-levels; fire plus LED overlap; no UI tint, no unseen objects. Use Ultica native cell size, existing tileset overlays; ASCII gameplay remains unchanged, optional terminal color only later. Benchmark hospital fire/many sources against baseline per [PERFORMANCE.md](PERFORMANCE.md).
