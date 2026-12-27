# Immersion audio

This pack uses the CC-Sounds effects-only release from Fris0uman (2025-11-15), originally based on SkyBreach's pack. The sound effect configuration is distributed under CC BY-SA 4.0 (see LICENSE-CC-BY-SA-4.0.txt). Individual recordings are subject to their own licenses as listed in the adjacent credits.md / credits.txt files; preserve these files when redistributing.

Source: https://github.com/Fris0uman/CDDA-Soundpacks/releases/tag/2025-11-15
Original effects-only ZIP SHA-256: 9c49965cd652ea62787aaf3e575507da6e8eba002a8d2343dc644014c048d4eb

Changes: excluded the Sampling Plus 1.0 metal door recording; the associated events use the existing CC-licensed safe-closing recording instead. Also omitted one hurt-f recording with conflicting embedded attribution; its event retains four other variants. No upstream music is included. The original instrumental score was generated specifically for Immersion using OpenAI Sound; the three Ogg Vorbis excerpts were level-adjusted, faded and encoded for game playback. No third-party soundtrack samples were used.

Installation: copy this CC-Sounds folder into the game's data/sound directory. Fresh configs select CC-Sounds automatically. Existing configs should select CC-Sounds under Options > General > Soundpack options, then restart the game. Check music, effect and ambient volumes.

CDDA uses the title playlist as the background fallback; MP3 players and stereos use the corresponding mp3 and sound playlists.

## Sound coverage audit (architecture overhaul follow-up)

The supplemental `immersion_sfx/sound_effects.json` covers previously silent
literal events and dynamic IDs used in the new locations. It adds 2,434
event/variant mappings in 127 grouped definitions, in addition to corrected
chain-gate and interior-door keys in the original definitions.

- Four original danger-score loops use the engine's existing danger channels
  (5–9, 10–14, 15–19 and 20+ visible hostiles). The existing music playlists
  are unchanged. These are short, quiet looping cues, not an engine or
  soundtrack replacement.
- New original generated and procedural effects include monster shrieks,
  deep/drowned groans, electronic signals, cough, hiss, starter failure,
  jackhammer, daytime ambience, quiet hearing-loss tones, impact cues,
  chimes, and an isolated brass alarm note. Per-file original-audio provenance
  is in `immersion_sfx/credits.md` and `music/immersion_danger/credits.md`.
- Previously licensed recordings are reused for appropriate categories such as
  bullet impacts, doors, traps, tools, vehicle horns, engine activity and
  bionics. These are fallback approximations, not individually recorded
  equivalents for every event.
- All 200 custom furniture models and 847 segment definitions have exact
  material-appropriate smash-success and smash-failure variants. Additional
  custom furniture in other Immersion packs, walkable floor types, and doors
  receive aliases without changing their gameplay definitions.
- Monster speech aliases cover custom zombie, feral, aquatic and robot IDs.
  For the 27 custom monster types that retain vanilla vocalization attacks,
  supplemental speech files reuse existing parent speech texts and volumes.
  This fixes missing speech lookups but does not add attacks to monsters that
  lack a vocalization trigger. Some danger effects may consequently remain
  silent in gameplay.
- Static audit: 165 of 169 literal ID/variant pairs have an exact mapping or
  a default fallback (165 of 168 after excluding intentional silence).
  The missing non-silent pairs are insect wings, the Foodperson mask voice,
  and the welcome announcement. The audit does not enumerate every dynamic
  vanilla creature, item, vehicle, or environment-specific variant.

Run offline from the repository root:

```sh
python .github/scripts/validate_immersion_audio.py
python .github/scripts/audit_immersion_audio_coverage.py --check
python build-scripts/validate_immersion_data.py
```

These checks do not substitute for in-game listening, engine data loading,
or validation of contextual mixing. The audio-only additions need no
recompiled executable; copy the updated CC-Sounds folder and corresponding
mod speech JSON files into the existing installation, then restart.


## Visual & Audio Polish 1.0

Three additional original instrumental ambient tracks, generated for Immersion
using OpenAI Sound, expand each of the existing title, mp3 and sound playlists
from three tracks to six. After the Rain, Concrete Horizon and Last Light are
75 seconds each, level-matched approximately to the prior score, gently faded
and encoded as Ogg Vorbis. They contain no imported third-party music.
The original tracks, danger channels and audio options are unchanged.

Door Security now emits a quiet native movement sound only after a successful
lock or unlock transition. Separate short original latch recordings are
registered as door_security/lock and door_security/unlock. The game API uses
normal hearing, sound settings and spatial volume; failed or cancelled actions
emit no latch event. The player-facing lock messages remain unchanged.
This C++ sound hook requires a newly compiled executable.
