# Immersion Camp Management 1.0 — preview
Enable **Immersion camp management (preview)** in Options → Tileset, then examine your own faction camp bulletin board. F8 (configurable in the camp input context) opens the native board. Existing camp ownership, resident assignment, missions, construction definitions, zones, activities and saves remain authoritative.

## Tabs
- Overview: real camp population, faction food stock, water and current jobs.
- Residents: inspect residents and open native assignment.
- Architect: search or filter loaded visible construction stages, view native material/tool requirements, skill thresholds, base labor and estimated camp food; choose individual tiles, lines or rectangles on the loaded map. Blueprints are native construction zones. Overlaps, vehicles and out-of-camp placements are rejected. Removing a zone does not undo existing partial construction.
- Zones: list camp zones and open the native zone manager.
- Work: native task priorities (1 highest, 5 lowest, 0 disabled). Enable the appropriate construction task to have residents perform blueprints physically in the loaded map.
- Schedule: all day, daily starting/ending hours (including overnight), or pause new work. Already-started jobs, emergency AI and explicit native orders are not interrupted. This is not an hourly sleep/eat/recreation schedule.
- Production: native one-off craft selection, including an adjacent workbench; one recurring order per resident at a loaded safe furniture workbench. Search available recipes, select batches, maintain nearby stock, or indefinitely repeat. Orders use native crafting, tools, skill checks and timing; the worker travels by native routing and performs local activity. No extra off-screen simulation. Stock mode counts accessible local inventory or charges, not global settlement storage. Recurring orders run before ordinary autonomous jobs when eligible; if blocked, normal work may proceed. Only ordinary solid-result recipes without special result effects or byproducts are eligible. Protected equipment, favorites, active items and foreign property are excluded from automatic component choices. Damaged or missing in-progress crafts stop the order until resolved or replaced. Stopping an order does not destroy already-started work.

No settlement alerts, Defense tab, or sidebar overhaul. This is an opt-in initial UI, not a complete colony simulation. Native map selection is used instead of an always-visible architect overlay. Zone editing and detailed resident and recipe inspection may open native screens. Camp food cost is an estimate; the existing NPC metabolism still accounts for local work. There is no global order queue, off-screen production, or custom resource ledger.

## Verification
Source-level syntax checks are not equivalent to the Windows tiles build or in-game verification. Test equipped-item transfer, shift boundaries, NPC walking, interrupted work, item and tool conservation, unavailable resources, concurrent workers, save/reload, and each fallback before promoting this preview to default. Keep the vanilla board available.
