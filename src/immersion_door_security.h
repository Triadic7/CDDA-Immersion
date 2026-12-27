#pragma once
#ifndef CATA_SRC_IMMERSION_DOOR_SECURITY_H
#define CATA_SRC_IMMERSION_DOOR_SECURITY_H

#include <cstdlib>
#include <optional>
#include <utility>

#include "map.h"
#include "mapdata.h"
#include "vpart_position.h"

namespace immersion_doors
{
struct lock_change {
    ter_str_id target;
    bool locking;
};

// Only reversible native mechanical locks. No electronic, alarmed, barred, damaged,
// boarded, glass, vehicle or generic "LOCKED" terrain is converted.
inline std::optional<lock_change> change_for( const ter_str_id &id )
{
    static const std::pair<ter_str_id, ter_str_id> pairs[] = {
        { ter_str_id( "t_door_c" ), ter_str_id( "t_door_locked" ) },
        { ter_str_id( "t_door_c_peep" ), ter_str_id( "t_door_locked_peep" ) },
        { ter_str_id( "t_door_metal_c" ), ter_str_id( "t_door_metal_pickable" ) }
    };
    for( const auto &pair : pairs ) {
        if( id == pair.first ) {
            return lock_change{ pair.second, true };
        }
        if( id == pair.second ) {
            return lock_change{ pair.first, false };
        }
    }
    return std::nullopt;
}

// The map has no door-facing/lock-side metadata. Require an unambiguous exterior
// threshold: cardinally adjacent indoor floor, opposite outdoor approach, and
// blocked perpendicular approaches. Do not guess for two indoor/outdoor sides.
inline bool correct_side( map &here, const tripoint_bub_ms &from,
                          const tripoint_bub_ms &door )
{
    const int dx = from.x() - door.x();
    const int dy = from.y() - door.y();
    if( from.z() != door.z() || std::abs( dx ) + std::abs( dy ) != 1 ||
        !here.inbounds( from ) || !here.inbounds( door ) ) {
        return false;
    }
    const tripoint_bub_ms opposite = door + tripoint_rel_ms{ -dx, -dy, 0 };
    const tripoint_bub_ms flank_a = door + tripoint_rel_ms{ -dy, dx, 0 };
    const tripoint_bub_ms flank_b = door + tripoint_rel_ms{ dy, -dx, 0 };
    if( !here.inbounds( opposite ) || !here.inbounds( flank_a ) || !here.inbounds( flank_b ) ) {
        return false;
    }
    return here.has_flag_ter( ter_furn_flag::TFLAG_INDOORS, from ) &&
           !here.is_outside( from ) && here.is_outside( opposite ) && here.passable( from ) &&
           here.passable( opposite ) && here.impassable( flank_a ) && here.impassable( flank_b ) &&
           !here.veh_at( from ) && !here.veh_at( door ) && !here.veh_at( opposite ) &&
           !here.has_furn( door ) && !here.impassable_field_at( door );
}

inline std::optional<lock_change> available_change( map &here, const tripoint_bub_ms &from,
        const tripoint_bub_ms &door )
{
    if( !here.inbounds( door ) ) {
        return std::nullopt;
    }
    const auto change = change_for( here.ter( door ).id() );
    return change && change->target.is_valid() && correct_side( here, from, door ) ?
           change : std::nullopt;
}

// Revalidate on execution, using native terrain storage (including world saves).
// ter_set resets damage, so explicitly preserve existing damage across lock changes.
inline bool toggle( map &here, const tripoint_bub_ms &from, const tripoint_bub_ms &door )
{
    const auto change = available_change( here, from, door );
    if( !change ) {
        return false;
    }
    const int damage = here.get_map_damage( door );
    if( !here.ter_set( door, change->target.id(), true ) ) {
        return false;
    }
    here.set_map_damage( door, damage );
    return true;
}
} // namespace immersion_doors
#endif
