# Smart Interaction 1.0 and Living World 2.0

Scope: development, stable-engine Immersion fork. Implementation based on development
181fec4991316aebe4f7505d22b26e8982615839. No new offscreen simulator, map generation,
menu redesign, new monsters, or CI workflow. Existing feature options govern behavior.

## Eight implementation phases

| Phase | Implementation |
| --- | --- |
| 1 — World context selection | Right-click visible tiles in Modern Controls uses the native safe left-click path preview, plus an explicit unobscuring target cursor even with no path. Preview is cleared before action, cancel, or native movement commit. Classic controls are untouched. |
| 2 — Corpse context actions | Visible accessible corpses get butcher/dissect, with explicit approach if not standing on the tile. Only reviving corpses get pulp, consistent with native smash. Use native tool checks, costs, method selection and pulp activity. |
| 3 — Examine parity | All visible same-level tiles have the actual E action, including native fallback cases. Distant examine approaches within one tile and compares target terrain/furniture/vehicle/creature snapshot at arrival. Door Security, vehicle, NPC, trap, pickup and tool prompts remain native. |
| 4 — Persistent physical home | Use the independent survivor record's home, and a saved NPC variable containing an absolute map-square stockpile coordinate. Establish a suitable home only from existing ordinary sites and loaded interior tiles, excluding camps, owned contents, vehicles, traps, danger, sealed/destroying terrain and no-NPC-pickup zones. |
| 5 — Capacity-driven unloading | Use maximum of native carried weight and volume utilization. Focus useful supplies from 50%, consider return at 75%, stop ordinary scavenging at 90%, unload toward 55%. Retain critical gear, ammo, emergency supplies and nested contents. Deposit one safe leaf/stack per native handling action. |
| 6 — Retrieval | Retrieve actual tagged/faction-owned items from reachable storage for hunger, thirst, medical needs, compatible empty-weapon ammo or study. Generic NPC scavenging excludes marked stockpile goods while Living World is enabled. Use native capacity and inventory insertion, exact map placement and removal only after insertion succeeds. |
| 7 — Timed reading | Share the camp reading checks; enumerate actual carried pocket items instead of worn roots. Study eligible skill books for one native chapter. Mark only autonomous study; urgent needs, combat, changed authority and unload cancel it, preventing the native load-time move catch-up from granting offscreen reading XP. |
| 8 — Routine and radio integration | Run optional active decisions after native emergencies and activities. Stagger searches every ten minutes per NPC ID, bound candidate storage search to four squares and approach to two submaps. Existing offscreen route planner may return an already-enrolled NPC home using its original budget; no offscreen deposit/retrieve/read. A rare existing scheduled radio report can reflect real active study, with no new report slots/history/map markers or private stockpile coordinates. |

## Native source audit

- game::try_get_left_click_action and game::safe_route_to create paths without moving; only
  explicit destination assignment starts native auto-movement. game::draw uses the existing
  preview trail; draw_cursor_unobscuring distinguishes the target.
- Character::set_destination, clear_destination, abort_automove, has_destination_activity and
  get_next_auto_move_direction already implement interruption and saved route/arrival data.
  The arrival marker is a normal saved ACT_TRAVELLING destination activity intercepted by
  game::handle_action; no new activity type or save format. Arrival checks range, z, visibility,
  current corpse status and examine snapshot before native dispatch. Failed/aborted route is
  cleared by ordinary auto-move. There is no automatic terrain smash on a vanished queued corpse.
- game::examine covers robot disabling, monster/NPC menus, appliances, vehicles, partial
  construction, traps, terminals, door security, terrain/furniture, fire, empty and sealed
  containers and pickup. can_examine_at omits some feedback-only interactions; using the E
  fallback rather than inventing an action for each terrain preserves that behavior.
- avatar::smash only pulps a corpse if item::can_revive; otherwise it bashes terrain/fields.
  game::butcher operates on the current tile, evaluates native tool qualities and presents the
  normal choices. Non-reviving corpses are not incorrectly treated as pulpable.
- npc::drop delegates to Character::drop and immediately advances a native drop activity.
  That activity uses relative placement and may overflow. To prevent accidental relocation,
  stockpile transfers use native map::add_item_or_charges_ret_loc with overflow=false plus
  item_location::remove_item after success. Retrieval uses native can_take_that and i_add
  with no wield/drop fallback, then removes the real map item. Costs use item_handling_cost.
  Items with on-drop effects, active items, liquids, and complex cargo are excluded.
- Native npc::find_item, good_for_pickup, pick_up_item and npc_pickup_from_stack remain the
  discretionary scavenging path. Existing native medical, reload, eating and equipment AI
  still decides what to do with retrieved supplies; stockpile code does not consume them.
- Character::check_read_condition identifies illiteracy, missing glasses, darkness, blindness,
  mastery, morale and driving. npc::can_read has branches that append failure text without
  returning false; autonomous study therefore uses the stricter existing camp check and skill
  training restrictions. read_activity_actor::finish calls native NPC skill progression.
- npc::on_load grants elapsed moves to active activities, so tagged autonomous study is canceled
  on unload/load rather than silently gaining a level while the map is unavailable.
- Existing overmapbuffer::advance_immersion_world processes at most 16 due records and only
  routes in already-loaded overmaps. Settlements/evacuation and radio holds retain priority.
  NPC saved values and existing home/route serialization carry new state without a schema change.
  Marked items use existing persistent item vars and faction ownership. No second inventory.
- Survivor Network uses its existing schedule, rosters, real NPCs and event-log sound. Study
  flavor is optional and only emitted when the speaker is actually engaged in marked reading.

## Verification and limitations

Engine regression cases are in tests/immersion_smoke_test.cpp under [immersion], including
arrival guard truth table, native destination cancellation, load thresholds, transfer transaction
failure/success, schedule staggering, unregistered actors and invalid reading material.

The complete engine checkout/build cache was not available in this workspace. Source was
retrieved at the exact development commit using the GitHub connector. Standalone policy tests
and whitespace checks can run locally; full Catch2 engine tests, Windows x64 compilation and
playtesting have to run on an available cached build. Do not dispatch CI automatically for this patch.

Intentional conservative behaviors:
- Storage is one current remembered tile per survivor. A full/invalid tile may be replaced on a
  later local search; old contents remain physically where they were, not migrated or duplicated.
- No simulated remote deposit/reading. If home is unloaded, optional storage work waits; existing
  abstract travel is the only remote behavior. New storage is found only in loaded, ordinary,
  visible indoor locations. A survivor with only essential gear may remain heavily loaded.
- Automatic study is interrupted on map unload or reload; a partially read chapter is restarted,
  not credited. Only skill books usable under the stricter reading check are selected.
- Native pulp cannot destroy already non-reviving corpses. Butcher/dissect remains available.
- For distant moving targets, revalidation uses a tile/subject snapshot, not an auto-follow action.
- Verify live NPC movement/reachability, furniture selection, item conservation and full-storage
  fallback, sleep/combat interruptions, skill gain, save/reload, and GUI preview rendering manually.
- No new configuration options or change to default theme, inventory, crafting, or doors.
