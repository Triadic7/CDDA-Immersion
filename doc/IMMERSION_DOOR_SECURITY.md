# Door Security 1.0

Stand on the indoor side, one cardinal tile away from a compatible closed exterior
door. Examine it using the configured Examine action (or mouse examine), then
select **Lock door** or **Unlock door**. Examine normally retains the native
interaction, including peepholes. A successful toggle costs one second of moves.

Supported native pairs: ordinary wood, wood with peephole, mechanically pickable
metal. Existing locked states persist through normal map saves. The toggle
preserves terrain damage and uses the native terrain replacement API with its
creature check. Native opening, lockpicking, bashing, traps, and closed/open states
are not overridden. Existing outside lockpicking remains possible.

The engine does not store door orientation or latch side. The action is offered
only where the indoor floor, opposite outside approach and blocked perpendicular
approaches identify an unambiguous exterior threshold. Both-indoor, both-outdoor,
diagonal, remote, open, damaged, boarded, alarmed, electronic, vehicle, glass,
makeshift, and other nonpaired doors are excluded. Nonpickable metal doors and
metal peephole doors have no compatible reversible native mechanical pair and
are excluded. No new lock metadata or save schema is introduced.

Tests cover the allowed transitions, native outside-opening/lockpick compatibility,
damage preservation, exterior and diagonal rejection, same-side ambiguity, and
excluded door types. Windows integration and GUI playtesting need the newly
compiled executable; old binaries cannot test changed C++.
