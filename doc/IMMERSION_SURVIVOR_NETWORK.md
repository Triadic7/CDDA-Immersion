# Survivor Network 1.0

Turn on a portable radio and carry it with you. A previously untuned radio
defaults to **Survivor network**. Activate the radio again to select that
channel or any of the existing weather/emergency tower stations. Your tuning
is retained when you switch the radio off. The world option **Survivor radio
network (Immersion)** is enabled by default and independent of Living World.

- Each game day has four to eight scheduled transmission opportunities, with
  gaps between them. Reception is not guaranteed: the radio must be powered,
  carried and tuned at the scheduled instant, the avatar awake and able to hear,
  and an eligible real survivor within 60 overmap tiles. Deep underground is
  out of range. Missed transmissions never accumulate.
- The receiver's region retains six to ten contact slots, filled only by
  eligible real independent NPCs in currently loaded regions. There may be
  fewer contacts when NPCs are scarce. Dead, allied, scripted and mission-bound
  NPCs cannot send new reports. Independent hostile NPCs are eligible.
- Reports give the contact's name and native overmap coordinates (level,
  overmap region and local tile). Match them to the map footer and place your
  own note if desired. No automatic map reveals, markers, quests, loot,
  dedicated history, new items or extra NPC spawning.
- Location reports identify the NPC's actual terrain or a nearby visible surface
  landmark in the same loaded overmap. Item, vehicle and enemy
  reports require an active NPC with native visibility of the real object or
  creature; nothing is created for a report. Off-screen horde warnings require
  an existing horde group at the speaker's tile. These are last-known reports,
  not guarantees that something remains there, is accessible or works.
- Rare meeting announcements give an actual NPC's current location and an
  intended 6–48-hour stay. The existing native and Living World off-screen
  movement schedulers honor the temporary pause when appropriate. Active AI,
  combat, evacuation, death and mission/companion authority can supersede it.
  No teleportation or guaranteed encounter.
- The normal message log receives the report and the existing radio static
  effect plays once. No added simulated noise or interruption. Vanilla tower
  stations keep normal scanning, power consumption, broadcast sounds and
  antenna behavior.
- Save state stores only a consumed broadcast instant, bounded regional NPC
  IDs and temporary meeting holds in the existing Immersion world save.
  Older saves without these optional members load normally.

Manual acceptance checks: use a fresh and an already-tuned radio; switch
stations, run out of battery, sleep across a scheduled time, carry two radios,
reload, cross a regional boundary, navigate to the reported coordinate,
and check that a meeting contact can be encountered and can die or leave.
