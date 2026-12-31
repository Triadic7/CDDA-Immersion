EVERYDAY CATACLYSM: LOST PROTOTYPES — stable 0.I target
Extract lost_prototypes to data/mods and enable when making a new world.
No executable changes. Standalone; no other Everyday Cataclysm mod required.

30 prototypes, 6 special enemies, 7 globally unique site IDs, 75 terrain cells, 300 weighted 24x24 mapgen alternatives (four per cell).
Each site has one fixed footprint with aligned stairs and seams; individual tiles randomly choose from 4 compatible handcrafted layout patterns. Site variants are mixed, not whole-site synchronized.
Only one restricted natural placement slot for each prototype; it may yield a damaged item or salvage, or nothing. No normal loot or enemy drops for completed prototypes, and no crafting recipes for them. The normal game item spawn rate affects actual loot.
All prototypes are restricted to the new sites in this build; vanilla labs, military and shops are unchanged. Note: no guarantee of any discovery; unique special eligibility is checked per overmap.
Research books appear at multiple sites; support recipes are book-learned and require fictional recovered substrate. The servicing tool repairs two proprietary materials using book-learned stock. Standard gun or device repair mechanics may still apply; not every vanilla repair action is research-locked.
Filter cartridges and sterile supplies unlock conventional usable consumables through research recipes; TerraCore itself uses normal battery purification. No automatic medical treatment, autonomous fabrication, passive greenhouse crop growth, new scanning functions or special optical overlay. Phoenix is single-use. Resonance blade is passive.
Aegis, Nullstalker, Breaker, Host, Sentinel and feral never enter ordinary zombie groups; special enemies are individually rolled once per eligible site. Leap, grab, reach, smash, poison field and faster movement reuse vanilla attacks.
Original approved sprites for 30 main items and 6 enemies; installed parts/furniture use same art, toggled gear shares art. Other equipment and documents use vanilla fallbacks. No custom worn overlays or damaged variants.

SITES AND MAIN PROTOTYPES:
Blacksite Research Annex: 3x3 surface tiles; partial floors [-1, -2]; 3% per-overmap eligibility; special enemy roll 60% if placed.
  XR-19 Behemoth, VX-7 Lancer, Aegis-4 Combat Suit, Argus Tactical Helmet, Warden S9
Lost Prototype Convoy: 2x2 surface tiles; partial floors []; 5% per-overmap eligibility; special enemy roll 10% if placed.
  Titan Electric Motor, Atlas Vehicle Storage Cell, Thunderhead C12
Advanced Biomedical Research Center: 2x3 surface tiles; partial floors [1, -1]; 4% per-overmap eligibility; special enemy roll 40% if placed.
  Lifeline Medical Station, Phoenix Trauma Kit, Asclepius Diagnostic Unit, Vitalis Recovery Bed, Borealis Environmental Suit
Experimental Engineering Complex: 3x2 surface tiles; partial floors [1]; 5% per-overmap eligibility; special enemy roll 25% if placed.
  Nomad Fabricator, Aegis Composite Plating, Helios Vehicle Solar Array, Verdant Growth Station
Executive Survival Shelter: 2x2 surface tiles; partial floors [-1, -2]; 3% per-overmap eligibility; special enemy roll 0% if placed.
  Haven Survival Module, TerraCore Filtration Unit, Glacium Preservation Unit, Helios Portable Power Module
Technology Exhibition Center: 3x3 surface tiles; partial floors [1]; 5% per-overmap eligibility; special enemy roll 5% if placed.
  Pathfinder Environmental Scanner, Endurance Power Cell, Nightwatch Optical System, Marathon Handheld Terminal
Remote Prototype Testing Site: 3x3 surface tiles; partial floors [-1]; 3% per-overmap eligibility; special enemy roll 50% if placed.
  Resonance Blade, Arcstrike M4, Ghostweave Recon Suit, Atlas Load Assistance Frame, Sentinel Composite Shield

Static checks: JSON parses, all custom and vanilla IDs referenced by mapgen and items resolve to the supplied data, main prototypes noncraftable, stairs and boundary access checked, archive validated. Game executable was not available; runtime loading, map generation, rendered orientation and actual balance still require in-game testing.
