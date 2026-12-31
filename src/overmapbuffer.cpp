#include "overmapbuffer.h"
#include "skill.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>

#include "avatar.h"
#include "display.h"
#include "immersion_survivor_radio.h"
#include "immersion_living_world.h"
#include "immersion_autonomy_policy.h"
#include "immersion_life.h"
#include "immersion_population_policy.h"
#include "immersion_door_security.h"
#include "math_parser_diag_value.h"
#include "sounds.h"
#include "basecamp.h"
#include "calendar.h"
#include "cata_assert.h"
#include "cata_utility.h"
#include "character.h"
#include "character_id.h"
#include "city.h"
#include "color.h"
#include "coordinates.h"
#include "cuboid_rectangle.h"
#include "debug.h"
#include "filesystem.h"
#include "faction.h"
#include "messages.h"
#include "game.h"
#include "line.h"
#include "item.h"
#include "item_location.h"
#include "json.h"
#include "flexbuffer_json.h"
#include "options.h"
#include "map.h"
#include "mapgendata.h"
#include "memory_fast.h"
#include "mod_manager.h"
#include "mongroup.h"
#include "monster.h"
#include "npc.h"
#include "omdata.h"
#include "overmap.h"
#include "overmap_connection.h"
#include "overmap_types.h"
#include "path_info.h"
#include "point.h"
#include "rng.h"
#include "simple_pathfinding.h"
#include "string_formatter.h"
#include "translations.h"
#include "vehicle.h"
#include "worldfactory.h"

static const oter_type_str_id oter_type_bridgehead_ground( "bridgehead_ground" );
static const oter_type_str_id oter_type_bridgehead_ramp( "bridgehead_ramp" );

// Moved from obsolete coordinate_conversions.h to its only remaining user.
static int omt_to_sm_copy( int a )
{
    return 2 * a;
}

overmapbuffer overmap_buffer;

overmapbuffer::overmapbuffer()
    : last_requested_overmap( nullptr )
{
}

const city_reference city_reference::invalid{ nullptr, tripoint_abs_sm(), -1 };

int city_reference::get_distance_from_bounds() const
{
    cata_assert( city != nullptr );
    return distance - omt_to_sm_copy( city->size );
}

int camp_reference::get_distance_from_bounds() const
{
    cata_assert( camp != nullptr );
    return distance - omt_to_sm_copy( 4 );
}

std::string overmapbuffer::terrain_filename( const point_abs_om &p )
{
    return string_format( "o.%d.%d", p.x(), p.y() );
}

cata_path overmapbuffer::player_filename( const point_abs_om &p )
{
    return PATH_INFO::player_base_save_path() + string_format( ".seen.%d.%d", p.x(), p.y() );
}

overmap &overmapbuffer::get( const point_abs_om &p )
{
    if( last_requested_overmap != nullptr && last_requested_overmap->pos() == p ) {
        return *last_requested_overmap;
    }

    const auto it = overmaps.find( p );
    if( it != overmaps.end() ) {
        return *( last_requested_overmap = it->second.get() );
    }

    // That constructor loads an existing overmap or creates a new one.
    overmap &new_om = *( overmaps[ p ] = std::make_unique<overmap>( p ) );
    immersion_loaded_regions.insert( p );
    overmap_count++;
    new_om.populate();
    // Note: fix_mongroups might load other overmaps, so overmaps.back() is not
    // necessarily the overmap at (x,y)
    fix_mongroups( new_om );
    fix_npcs( new_om );

    last_requested_overmap = &new_om;
    return new_om;
}

void overmapbuffer::create_custom_overmap( const point_abs_om &p, overmap_special_batch &specials )
{
    if( last_requested_overmap != nullptr ) {
        auto om_iter = overmaps.find( p );
        if( om_iter != overmaps.end() && om_iter->second.get() == last_requested_overmap ) {
            last_requested_overmap = nullptr;
        }
    }
    overmap &new_om = *( overmaps[ p ] = std::make_unique<overmap>( p ) );
    immersion_loaded_regions.insert( p );
    overmap_count++;
    new_om.populate( specials );
}

void overmapbuffer::fix_mongroups( overmap &new_overmap )
{
    for( auto it = new_overmap.zg.begin(); it != new_overmap.zg.end(); ) {
        mongroup &mg = it->second;
        // spawn related code simply sets population to 0 when they have been
        // transformed into spawn points on a submap, the group can then be removed
        if( mg.empty() ) {
            new_overmap.zg.erase( it++ );
            continue;
        }
        // Inside the bounds of the overmap?
        point_abs_om omp;
        point_om_sm sm_rem;
        std::tie( omp, sm_rem ) = project_remain<coords::om>( mg.abs_pos.xy() );
        if( omp == new_overmap.pos() ) {
            ++it;
            continue;
        }
        if( !has( omp ) ) {
            // Don't generate new overmaps, as this can be called from the
            // overmap-generating code.
            ++it;
            continue;
        }
        overmap &om = get( omp );
        om.spawn_mon_group( mg, 1 );
        new_overmap.zg.erase( it++ );
    }
}

void overmapbuffer::fix_nemesis( overmap &new_overmap )
{
    for( std::multimap<tripoint_om_sm, mongroup>::iterator it = new_overmap.zg.begin();
         it != new_overmap.zg.end(); ) {
        mongroup &mg = it->second;

        //if it's not the nemesis, continue
        if( mg.behaviour != mongroup::horde_behaviour::nemesis ) {
            ++it;
            continue;
        }

        point_abs_om omp;
        point_om_sm sm_rem;
        std::tie( omp, sm_rem ) = project_remain<coords::om>( mg.abs_pos.xy() );
        //if the nemesis's abs coordinates put it in this overmap, it belongs here
        if( omp == new_overmap.pos() ) {
            ++it;
            continue;
        }

        //otherwise, place it in the overmap that corresponds to its abs_sm coords
        overmap &om = get( omp );
        om.spawn_mon_group( mg, 1 );
        new_overmap.zg.erase( it++ );
        //there should only be one nemesis, so we can break after finding it
        break;
    }
}

void overmapbuffer::fix_npcs( overmap &new_overmap )
{
    // First step: move all npcs that are located outside of the given overmap
    // into a separate container. After that loop, new_overmap.npcs is no
    // accessed anymore!
    decltype( overmap::npcs ) to_relocate;
    for( auto it = new_overmap.npcs.begin(); it != new_overmap.npcs.end(); ) {
        npc &np = **it;
        const tripoint_abs_omt npc_omt_pos = np.pos_abs_omt();
        const point_abs_om npc_om_pos = project_to<coords::om>( npc_omt_pos.xy() );
        if( npc_om_pos == new_overmap.pos() ) {
            // NPC is still in the same overmap (common case), nothing to do
            ++it;
            continue;
        }
        to_relocate.push_back( *it );
        it = new_overmap.npcs.erase( it );
    }
    // Second step: put them back where they belong. This step involves loading
    // new overmaps (via `get`), which does in turn call this function for the
    // newly loaded overmaps. This in turn may move NPCs from the second overmap
    // back into the first overmap. This messes up the iteration of it. The
    // iteration is therefore done in a separate step above (which does *not*
    // involve loading new overmaps).
    for( auto &ptr : to_relocate ) {
        npc &np = *ptr;
        const tripoint_abs_omt npc_omt_pos = np.pos_abs_omt();
        const point_abs_om npc_om_pos = project_to<coords::om>( npc_omt_pos.xy() );
        const point_abs_om loc = new_overmap.pos();
        if( !has( npc_om_pos ) ) {
            // This can't really happen without save editing
            // Just move the NPC back into the bounds of new_overmap, as close
            // as possible to where they were supposed to be.
            debugmsg( "NPC %s is out of bounds at %s, on non-generated overmap %s",
                      np.get_name(), npc_omt_pos.to_string(), loc.to_string() );
            // bounding box for new_overmap in omt coords
            const half_open_rectangle<point_abs_omt> om_bounds( project_to<coords::omt>( loc ),
                    project_to<coords::omt>( loc + point( 1, 1 ) ) ); // NOLINT(cata-use-named-point-constants)
            const tripoint_abs_omt adjusted_omt_pos( clamp( npc_omt_pos.xy(), om_bounds ),  npc_omt_pos.z() );
            np.spawn_at_omt( adjusted_omt_pos );
            new_overmap.npcs.push_back( ptr );
            continue;
        }

        // Simplest case: just move the pointer
        get( npc_om_pos ).insert_npc( ptr );
    }
}

void overmapbuffer::save()
{
    for( auto &omp : overmaps ) {
        // Note: this may throw io errors from std::ofstream
        omp.second->save();
    }
}

void overmapbuffer::reset()
{
    immersion_loaded_regions.clear();
    immersion_region_cursor.reset();
    immersion_group_cursor.clear();
    immersion_group_offset.clear();
    immersion_census_due.clear();
    overmaps.clear();
    last_requested_overmap = nullptr;
}

void overmapbuffer::clear()
{
    survivor_radio_rosters.clear();
    survivor_radio_recent.clear();
    survivor_radio_meetings.clear();
    survivor_radio_last = calendar::before_time_starts;
    survivor_radio_last_slot = -1;
    survivor_radio_status.clear();
    immersion_actors.clear();
    immersion_due.clear();
    immersion_sites.clear();
    immersion_expeditions.clear();
    immersion_expedition_owner.clear();
    immersion_regions.clear();
    immersion_seeded_cities.clear();
    immersion_city_progress.clear();
    immersion_settlements.clear();
    immersion_loaded_regions.clear();
    immersion_region_cursor.reset();
    immersion_group_cursor.clear();
    immersion_group_offset.clear();
    immersion_census_due.clear();
    immersion_spawn_window = calendar::before_time_starts;
    immersion_spawned = 0;
    immersion_spawn_limit = 40;
    immersion_noise.clear();
    immersion_noise_since = calendar::turn_zero;
    overmaps.clear();
    known_non_existing.clear();
    placed_unique_specials.clear();
    unique_special_count.clear();
    overmap_count = 0;
    major_river_count = 0;
    last_requested_overmap = nullptr;
}

const regional_settings &overmapbuffer::get_settings( const tripoint_abs_omt &p )
{
    overmap *om = get_om_global( p ).om;
    return om->get_settings();
}

void overmapbuffer::add_note( const tripoint_abs_omt &p, const std::string &message )
{
    overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->add_note( om_loc.local, message );
}

void overmapbuffer::delete_note( const tripoint_abs_omt &p )
{
    if( has_note( p ) ) {
        overmap_with_local_coords om_loc = get_om_global( p );
        om_loc.om->delete_note( om_loc.local );
    }
}

void overmapbuffer::mark_note_dangerous( const tripoint_abs_omt &p, int radius, bool is_dangerous )
{
    if( has_note( p ) ) {
        overmap_with_local_coords om_loc = get_om_global( p );
        om_loc.om->mark_note_dangerous( om_loc.local, radius, is_dangerous );
    }
}

void overmapbuffer::add_extra( const tripoint_abs_omt &p, const map_extra_id &id )
{
    overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->add_extra( om_loc.local, id );
}

void overmapbuffer::delete_extra( const tripoint_abs_omt &p )
{
    if( has_extra( p ) ) {
        overmap_with_local_coords om_loc = get_om_global( p );
        om_loc.om->delete_extra( om_loc.local );
    }
}

overmap *overmapbuffer::get_existing( const point_abs_om &p )
{
    if( last_requested_overmap && last_requested_overmap->pos() == p ) {
        return last_requested_overmap;
    }
    const auto it = overmaps.find( p );
    if( it != overmaps.end() ) {
        return last_requested_overmap = it->second.get();
    }
    if( known_non_existing.count( p ) > 0 ) {
        // This overmap does not exist on disk (this has already been
        // checked in a previous call of this function).
        return nullptr;
    }

    cata_path path;

    const std::string terfilename = overmapbuffer::terrain_filename( p );
    const std::filesystem::path terfilename_path = std::filesystem::u8path( terfilename );

    if( world_generator->active_world->has_compression_enabled() ) {
        assure_dir_exist( PATH_INFO::world_base_save_path() / zzip_overmap_directory );
        path = PATH_INFO::world_base_save_path() / zzip_overmap_directory / terfilename_path
               +
               zzip_suffix;
    } else {
        assure_dir_exist( PATH_INFO::world_base_save_path() );
        path = PATH_INFO::world_base_save_path() / terfilename_path;
    }

    if( file_exist( path ) ) {
        // File exists, load it normally (the get function
        // indirectly call overmap::open to do so).
        return &get( p );
    }
    // File does not exist (or not readable which is essentially
    // the same for our usage). A second call of this function with
    // the same coordinates will not check the file system, and
    // return early.
    // If the overmap had been created in the mean time, the previous
    // loop would have found and returned it.
    known_non_existing.insert( p );
    return nullptr;
}

bool overmapbuffer::has( const point_abs_om &p )
{
    return get_existing( p ) != nullptr;
}

overmap_with_local_coords
overmapbuffer::get_om_global( const point_abs_omt &p )
{
    return get_om_global( tripoint_abs_omt( p, 0 ) );
}

overmap_with_local_coords
overmapbuffer::get_om_global( const tripoint_abs_omt &p )
{
    point_abs_om om_pos;
    point_om_omt local;
    std::tie( om_pos, local ) = project_remain<coords::om>( p.xy() );
    overmap *om = &get( om_pos );
    return { om, tripoint_om_omt( local, p.z() ) };
}

overmap_with_local_coords
overmapbuffer::get_existing_om_global( const point_abs_omt &p )
{
    return get_existing_om_global( tripoint_abs_omt( p, 0 ) );
}

overmap_with_local_coords
overmapbuffer::get_existing_om_global( const tripoint_abs_omt &p )
{
    point_abs_om om_pos;
    point_om_omt local;
    std::tie( om_pos, local ) = project_remain<coords::om>( p.xy() );
    overmap *om = get_existing( om_pos );
    if( om == nullptr ) {
        return overmap_with_local_coords{ nullptr, tripoint_om_omt() };
    }

    return overmap_with_local_coords{ om, tripoint_om_omt( local, p.z() ) };
}

bool overmapbuffer::is_omt_generated( const tripoint_abs_omt &loc )
{
    if( overmap_with_local_coords om_loc = get_existing_om_global( loc ) ) {
        return om_loc.om->is_omt_generated( om_loc.local );
    }

    // If the overmap doesn't exist, then for sure the local mapgen
    // hasn't happened.
    return false;
}

bool overmapbuffer::has_note( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->has_note( om_loc.local );
    }
    return false;
}

bool overmapbuffer::is_marked_dangerous( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->is_marked_dangerous( om_loc.local );
    }
    return false;
}

const std::string &overmapbuffer::note( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->note( om_loc.local );
    }
    static const std::string empty_string;
    return empty_string;
}

int overmapbuffer::note_danger_radius( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->note_danger_radius( om_loc.local );
    }
    return -1;
}

bool overmapbuffer::has_extra( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->has_extra( om_loc.local );
    }
    return false;
}

const map_extra_id &overmapbuffer::extra( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->extra( om_loc.local );
    }
    static const map_extra_id id;
    return id;
}

bool overmapbuffer::is_explored( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->is_explored( om_loc.local );
    }
    return false;
}

void overmapbuffer::toggle_explored( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->explored( om_loc.local ) = !om_loc.om->explored( om_loc.local );
}

bool overmapbuffer::distance_limit( const int distance, const tripoint_abs_omt &origin_pos,
                                    const tripoint_abs_omt &picked_pos )
{
    return rl_dist( origin_pos, picked_pos ) <= distance;
}

bool overmapbuffer::distance_limit_line( const int distance, const tripoint_abs_omt &origin_pos,
        const tripoint_abs_omt &picked_pos )
{
    return rl_dist( origin_pos, picked_pos ) == distance;
}

bool overmapbuffer::has_horde( const tripoint_abs_omt &p )
{
    for( mongroup * const &m : overmap_buffer.monsters_at( p ) ) {
        if( m->horde ) {
            return true;
        }
    }

    return false;
}

int overmapbuffer::get_horde_size( const tripoint_abs_omt &p )
{
    int horde_size = 0;
    for( mongroup * const &m : overmap_buffer.monsters_at( p ) ) {
        if( m->horde ) {
            if( !m->monsters.empty() ) {
                horde_size += m->monsters.size();
            } else {
                // We don't know how large this will actually be, because
                // population "1" can still result in a zombie pack.
                // So we double the population as an estimate to make
                // hordes more likely to be visible on the overmap.
                horde_size += m->population * 2;
            }
        }
    }

    return horde_size;
}

bool overmapbuffer::has_camp( const tripoint_abs_omt &p )
{
    if( p.z() ) {
        return false;
    }

    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc ) {
        return false;
    }

    for( const basecamp &v : om_loc.om->camps ) {
        if( v.camp_omt_pos().xy() == p.xy() ) {
            return true;
        }
    }

    return false;
}

bool overmapbuffer::has_vehicle( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc ) {
        return false;
    }

    for( const auto &v : om_loc.om->vehicles ) {
        if( v.second.p.xy() == om_loc.local.xy() ) {
            return true;
        }
    }

    return false;
}

std::vector<om_vehicle> overmapbuffer::get_vehicle( const tripoint_abs_omt &p )
{
    std::vector<om_vehicle> result;
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc ) {
        return result;
    }
    for( const auto &ov : om_loc.om->vehicles ) {
        if( ov.second.p.xy() == om_loc.local.xy() ) {
            result.push_back( ov.second );
        }
    }
    return result;
}

std::string overmapbuffer::get_vehicle_ter_sym( const tripoint_abs_omt &omt )
{
    std::string ter_sym;
    std::vector<om_vehicle> vehicles = overmap_buffer.get_vehicle( omt );
    int distance = std::max( OVERMAP_DEPTH, OVERMAP_HEIGHT ) + 1;
    for( om_vehicle vehicle : vehicles ) {
        int temp_distance = std::abs( vehicle.p.z() - omt.z() );
        if( temp_distance < distance ) {
            distance = temp_distance;
            if( vehicle.p.z() == omt.z() ) {
                return "c"; // Break to always show vehicles on current level first
            } else if( vehicle.p.z() > omt.z() ) {
                ter_sym = "^";
            } else {
                ter_sym = "v";
            }
        }
    }

    return ter_sym;
}

std::string overmapbuffer::get_vehicle_tile_id( const tripoint_abs_omt &omt )
{
    std::string tile_id;
    std::vector<om_vehicle> vehicles = overmap_buffer.get_vehicle( omt );
    int distance = std::max( OVERMAP_DEPTH, OVERMAP_HEIGHT ) + 1;
    for( om_vehicle vehicle : vehicles ) {
        int temp_distance = std::abs( vehicle.p.z() - omt.z() );
        if( temp_distance < distance ) {
            distance = temp_distance;
            if( vehicle.p.z() == omt.z() ) {
                return "overmap_remembered_vehicle"; // Break to always show vehicles on current level first
            } else if( vehicle.p.z() > omt.z() ) {
                tile_id = "overmap_remembered_vehicle_above";
            } else {
                tile_id = "overmap_remembered_vehicle_below";
            }
        }
    }

    return tile_id;
}

void overmapbuffer::signal_hordes( const tripoint_abs_sm &center, const int sig_power )
{
    // Record sustained local noise, never a world-wide player heat map. Cap both
    // distinct cells and per-cell intensity between settlement censuses.
    if( get_option<bool>( "IMM_LIVING_WORLD" ) && get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) &&
        sig_power >= 15 && center.z() == 0 ) {
        const tripoint_abs_omt pos = project_to<coords::omt>( center );
        if( immersion_noise.size() < 1024 || immersion_noise.count( pos ) != 0 ) {
            int &noise = immersion_noise[pos];
            noise = std::min( 100, noise + std::min( 5, sig_power / 15 ) );
        }
    }
    const int radius = sig_power;
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        const point_abs_sm abs_pos_om = project_to<coords::sm>( om->pos() );
        const tripoint_rel_sm rel_pos = center - abs_pos_om;
        // overmap::signal_hordes expects a coordinate relative to the overmap, this is easier
        // for processing as the monster group stores is location as relative coordinates, too.
        om->signal_hordes( rel_pos, sig_power );
    }
}

void overmapbuffer::signal_nemesis( const tripoint_abs_sm &p )
{

    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        omp.second->signal_nemesis( p );
    }

}

void overmapbuffer::add_nemesis( const tripoint_abs_omt &p )
{
    //takes location from kill_nemesis mission and adds a nemesis monstergroup into the overmap

    const tripoint_abs_om loc = project_to<coords::om>( p );
    overmap *om = get_existing( loc.xy() );
    om->place_nemesis( p );

}

void overmapbuffer::process_mongroups()
{
    // arbitrary radius to include nearby overmaps (aside from the current one)
    const int radius = MAPSIZE * 2;
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        om->process_mongroups();
    }
}

void overmapbuffer::move_hordes()
{
    // arbitrary radius to include nearby overmaps (aside from the current one)
    const int radius = MAPSIZE * 2;
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        om->move_hordes();
    }
}

void overmapbuffer::move_nemesis()
{
    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        omp.second->move_nemesis();
        fix_nemesis( *omp.second );
    }
}

void overmapbuffer::remove_nemesis()
{
    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        bool nemesis_removed = omp.second->remove_nemesis();
        if( nemesis_removed ) {
            break;
        }
    }
}

std::vector<mongroup *> overmapbuffer::monsters_at( const tripoint_abs_omt &p )
{
    // (x,y) are overmap terrain coordinates, they spawn 2x2 submaps,
    // but monster groups are defined with submap coordinates.
    tripoint_abs_sm p_sm = project_to<coords::sm>( p );
    std::vector<mongroup *> result;
    for( const point &offset : std::array<point, 4> { { { point::zero }, { point::south }, { point::east }, { point::south_east } } } ) {
        std::vector<mongroup *> tmp = groups_at( p_sm + offset );
        result.insert( result.end(), tmp.begin(), tmp.end() );
    }
    return result;
}

std::vector<mongroup *> overmapbuffer::groups_at( const tripoint_abs_sm &p )
{
    std::vector<mongroup *> result;
    point_om_sm sm_within_om;
    point_abs_om omp;
    std::tie( omp, sm_within_om ) = project_remain<coords::om>( p.xy() );
    if( !has( omp ) ) {
        return result;
    }
    overmap &om = get( omp );
    auto groups_range = om.zg.equal_range( tripoint_om_sm( sm_within_om, p.z() ) );
    for( auto it = groups_range.first; it != groups_range.second; ++it ) {
        mongroup &mg = it->second;
        if( mg.empty() ) {
            continue;
        }
        result.push_back( &mg );
    }
    return result;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-noreturn"
std::array<std::array<scent_trace, 3>, 3> overmapbuffer::scents_near( const tripoint_abs_omt
        &origin )
{
    std::array<std::array<scent_trace, 3>, 3> found_traces;

    for( int x = -1; x <= 1 ; ++x ) {
        for( int y = -1; y <= 1; ++y ) {
            tripoint_abs_omt iter = origin + point( x, y );
            found_traces[x + 1][y + 1] = scent_at( iter );
        }
    }

    return found_traces;
}
#pragma GCC diagnostic pop

scent_trace overmapbuffer::scent_at( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->scent_at( p );
    }
    return scent_trace();
}

void overmapbuffer::set_scent( const tripoint_abs_omt &loc, int strength )
{
    const overmap_with_local_coords om_loc = get_om_global( loc );
    scent_trace new_scent( calendar::turn, strength );
    om_loc.om->set_scent( loc, new_scent );
}

void overmapbuffer::move_vehicle( vehicle *veh, const point_abs_ms &old_msp )
{
    const point_abs_ms new_msp = veh->pos_abs().xy();
    const point_abs_omt old_omt = project_to<coords::omt>( old_msp );
    const point_abs_omt new_omt = project_to<coords::omt>( new_msp );
    const overmap_with_local_coords old_om_loc = get_om_global( old_omt );
    const overmap_with_local_coords new_om_loc = get_om_global( new_omt );
    if( old_om_loc.om == new_om_loc.om ) {
        new_om_loc.om->vehicles[veh->om_id].p = new_om_loc.local;
    } else {
        old_om_loc.om->vehicles.erase( veh->om_id );
        add_vehicle( veh );
    }
}

void overmapbuffer::remove_camp( const basecamp &camp )
{
    const point_abs_omt omt = camp.camp_omt_pos().xy();
    const overmap_with_local_coords om_loc = get_om_global( omt );
    std::vector<basecamp> &camps = om_loc.om->camps;
    for( auto it = camps.begin(); it != camps.end(); ++it ) {
        if( it->camp_omt_pos().xy() == omt ) {
            camps.erase( it );
            return;
        }
    }
}

void overmapbuffer::remove_vehicle( const vehicle *veh )
{
    const tripoint_abs_omt omt = veh->pos_abs_omt();
    const overmap_with_local_coords om_loc = get_existing_om_global( omt );
    if( !om_loc.om ) {
        debugmsg( "Can't find overmap for vehicle at %s", omt.to_string_writable() );
        return;
    }
    om_loc.om->vehicles.erase( veh->om_id );
}

void overmapbuffer::add_vehicle( vehicle *veh )
{
    const tripoint_abs_omt omt = veh->pos_abs_omt();
    const overmap_with_local_coords om_loc = get_existing_om_global( omt );
    if( !om_loc.om ) {
        debugmsg( "Can't find overmap for vehicle at %s", omt.to_string_writable() );
        return;
    }
    int id = om_loc.om->vehicles.size() + 1;
    // this *should* be unique but just in case
    while( om_loc.om->vehicles.count( id ) > 0 ) {
        id++;
    }
    om_vehicle &tracked_veh = om_loc.om->vehicles[id];
    tracked_veh.p = om_loc.local;
    tracked_veh.name = veh->name;
    veh->om_id = id;
}

void overmapbuffer::add_camp( const basecamp &camp )
{
    const point_abs_omt omt = camp.camp_omt_pos().xy();
    const overmap_with_local_coords om_loc = get_om_global( omt );
    om_loc.om->add_camp( omt, camp );
}

om_vision_level overmapbuffer::seen( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->seen( om_loc.local );
    }
    return om_vision_level::unseen;
}

void overmapbuffer::set_seen( const tripoint_abs_omt &p, om_vision_level seen )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->set_seen( om_loc.local, seen );
}

bool overmapbuffer::seen_more_than( const tripoint_abs_omt &p, om_vision_level test )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->seen( om_loc.local ) > test;
    }
    return false;
}

const oter_id &overmapbuffer::ter( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->ter( om_loc.local );
}

const oter_id &overmapbuffer::ter_existing( const tripoint_abs_omt &p )
{
    static const oter_id ot_null;
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc.om ) {
        return ot_null;
    }
    return om_loc.om->ter( om_loc.local );
}

void overmapbuffer::ter_set( const tripoint_abs_omt &p, const oter_id &id )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->ter_set( om_loc.local, id );
}

std::optional<mapgen_arguments> *overmapbuffer::mapgen_args( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->mapgen_args( om_loc.local );
}

std::string *overmapbuffer::join_used_at( const std::pair<tripoint_abs_omt, cube_direction> &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p.first );
    return om_loc.om->join_used_at( { om_loc.local, p.second } );
}

std::vector<oter_id> overmapbuffer::predecessors( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->predecessors( om_loc.local );
}

int overmapbuffer::highest_omt_point( tripoint_abs_omt loc )
{
    for( int i = OVERMAP_HEIGHT; i >= OVERMAP_DEPTH * -1; i-- ) {
        loc.z() = i;
        if( !ter( loc )->can_see_down_through() ) {
            return i;
        }
    }

    return 0;
}

bool overmapbuffer::reveal( const point_abs_omt &center, int radius, int z )
{
    return reveal( tripoint_abs_omt( center, z ), radius );
}

bool overmapbuffer::reveal( const tripoint_abs_omt &center, int radius )
{
    return reveal( center, radius, []( const oter_id & ) {
        return true;
    } );
}

bool overmapbuffer::reveal( const tripoint_abs_omt &center, int radius,
                            const std::function<bool( const oter_id & )> &filter )
{
    int radius_squared = radius * radius;
    bool result = false;
    for( int i = -radius; i <= radius; i++ ) {
        for( int j = -radius; j <= radius; j++ ) {
            const tripoint_abs_omt p = center + point( i, j );
            if( seen( p ) == om_vision_level::full ) {
                continue;
            }
            if( trigdist && i * i + j * j > radius_squared ) {
                continue;
            }
            if( !filter( ter( p ) ) ) {
                continue;
            }
            result = true;
            set_seen( p, om_vision_level::full );
        }
    }
    return result;
}

overmap_path_params overmap_path_params::for_player()
{
    overmap_path_params ret;
    // 24 tiles = 24 seconds walking
    ret.set_cost( oter_travel_cost_type::road, 24 );
    ret.set_cost( oter_travel_cost_type::dirt_road, 24 );
    ret.set_cost( oter_travel_cost_type::field, 36 );
    ret.set_cost( oter_travel_cost_type::trail, 43 );
    ret.set_cost( oter_travel_cost_type::shore, 48 );
    ret.set_cost( oter_travel_cost_type::forest, 72 );
    ret.set_cost( oter_travel_cost_type::swamp, 240 );
    ret.set_cost( oter_travel_cost_type::other, 72 );
    ret.allow_diagonal = true;
    return ret;
}

overmap_path_params overmap_path_params::for_npc()
{
    overmap_path_params ret = overmap_path_params::for_player();
    ret.only_known_by_player = false;
    ret.avoid_danger = false;
    return ret;
}

overmap_path_params overmap_path_params::for_land_vehicle( float offroad_coeff, bool tiny,
        bool amphibious )
{
    const bool can_offroad = offroad_coeff >= 0.05;
    overmap_path_params ret;
    ret.set_cost( oter_travel_cost_type::road, 8 ); // limited by vehicle autodrive speed
    const int field_cost = can_offroad ? std::lround( 12 / std::min( 1.0f, offroad_coeff ) ) : -1;
    ret.set_cost( oter_travel_cost_type::field, field_cost );
    ret.set_cost( oter_travel_cost_type::dirt_road, field_cost );
    ret.set_cost( oter_travel_cost_type::trail,
                  ( can_offroad && tiny ) ? field_cost + 8 : -1 );
    if( amphibious ) {
        const overmap_path_params boat_params = overmap_path_params::for_watercraft();
        ret.set_cost( oter_travel_cost_type::water, boat_params.get_cost( oter_travel_cost_type::water ) );
        ret.set_cost( oter_travel_cost_type::shore, boat_params.get_cost( oter_travel_cost_type::shore ) );
    }
    return ret;
}

overmap_path_params overmap_path_params::for_watercraft()
{
    overmap_path_params ret;
    ret.set_cost( oter_travel_cost_type::water, 8 ); // limited by vehicle autodrive speed
    ret.set_cost( oter_travel_cost_type::shore, 16 );
    return ret;
}

overmap_path_params overmap_path_params::for_aircraft()
{
    overmap_path_params ret;
    ret.set_cost( oter_travel_cost_type::air, 8 ); // limited by vehicle autodrive speed
    return ret;
}

static int get_terrain_cost( const tripoint_abs_omt &omt_pos, const overmap_path_params &params )
{
    if( params.only_known_by_player &&
        !overmap_buffer.seen_more_than( omt_pos, om_vision_level::vague ) ) {
        return -1;
    }
    if( params.avoid_danger && overmap_buffer.is_marked_dangerous( omt_pos ) ) {
        return -1;
    }
    const oter_id &oter = overmap_buffer.ter_existing( omt_pos );
    return params.get_cost( oter->get_travel_cost_type() );
}

static bool is_ramp( const tripoint_abs_omt &omt_pos )
{
    const oter_id &oter = overmap_buffer.ter_existing( omt_pos );
    return ( oter->get_type_id() == oter_type_bridgehead_ground ) ||
           ( oter->get_type_id() == oter_type_bridgehead_ramp );
}

pf::simple_path<tripoint_abs_omt> overmapbuffer::get_travel_path(
    const tripoint_abs_omt &src, const tripoint_abs_omt &dest, const overmap_path_params &params )
{
    if( src.is_invalid() || dest.is_invalid() ) {
        return {};
    }

    const pf::omt_scoring_fn estimate = [&]( tripoint_abs_omt pos ) {
        int cur_cost = get_terrain_cost( pos, params );
        if( cur_cost < 0 ) {
            if( pos == src ) {
                cur_cost = 0;
            } else {
                return pf::omt_score::rejected;
            }
        }
        return pf::omt_score( cur_cost, is_ramp( pos ) );
    };

    constexpr int radius = 4 * OMAPX; // radius of search in OMTs = 4 overmaps
    const pf::simple_path<tripoint_abs_omt> &path = pf::find_overmap_path( src, dest, radius, estimate,
            g->display_om_pathfinding_progress, std::nullopt, params.allow_diagonal );
    return path;
}

bool overmapbuffer::reveal_route( const tripoint_abs_omt &source, const tripoint_abs_omt &dest,
                                  int radius, bool road_only )
{
    static const int RADIUS = 4;            // Maximal radius of search (in overmaps)
    static const point_rel_omt O( RADIUS * OMAPX,
                                  RADIUS * OMAPY );   // half-height of the area to search in

    if( source.is_invalid() || dest.is_invalid() ) {
        return false;
    }

    // Local source - center of the local area
    const point_rel_omt start( O );
    // To convert local coordinates to global ones
    const tripoint_abs_omt base = source - start;
    // Local destination - relative to base
    const point_rel_omt finish = ( dest - base ).xy();

    const auto get_ter_at = [&]( const point_rel_omt & p ) {
        return ter( base + p );
    };

    const oter_id oter = get_ter_at( start );
    const auto connection = overmap_connections::guess_for( oter );

    if( !connection ) {
        return false;
    }

    const pf::two_node_scoring_fn<point_rel_omt> estimate =
        [&]( pf::directed_node<point_rel_omt> cur,
    const std::optional<pf::directed_node<point_rel_omt>> & ) {
        int cost = 0;
        const oter_id oter = get_ter_at( cur.pos );
        if( !connection->has( oter ) ) {
            if( road_only ) {
                return pf::node_score::rejected;
            }
            if( is_river( oter ) ) {
                return pf::node_score::rejected; // Can't walk on water
            }
            // Allow going slightly off-road to overcome small obstacles (e.g. craters),
            // but heavily penalize that to make roads preferable
            cost = 250;
        }
        return pf::node_score( cost, manhattan_dist( finish, cur.pos ) );
    };

    // TODO: use overmapbuffer::get_travel_path() with appropriate params instead
    const auto path = pf::greedy_path( start, finish, 2 * O, estimate );

    for( const auto &node : path.nodes ) {
        reveal( base + node.pos, radius );
    }
    return !path.nodes.empty();
}

bool overmapbuffer::check_ot_existing( const std::string &type, ot_match_type match_type,
                                       const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( loc );
    if( !om_loc ) {
        return false;
    }
    return om_loc.om->check_ot( type, match_type, om_loc.local );
}

bool overmapbuffer::check_overmap_special_type_existing(
    const overmap_special_id &id, const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( loc );
    if( !om_loc ) {
        return false;
    }
    return om_loc.om->check_overmap_special_type( id, om_loc.local );
}

std::optional<overmap_special_id> overmapbuffer::overmap_special_at(
    const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_om_global( loc );
    return om_loc.om->overmap_special_at( om_loc.local );
}

std::optional<mapgen_arguments> overmapbuffer::get_existing_omt_stack_arguments(
    const point_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->get_existing_omt_stack_arguments( p );
}

bool overmapbuffer::check_ot( const std::string &type, ot_match_type match_type,
                              const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->check_ot( type, match_type, om_loc.local );
}

bool overmapbuffer::check_overmap_special_type( const overmap_special_id &id,
        const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_om_global( loc );
    return om_loc.om->check_overmap_special_type( id, om_loc.local );
}

void overmapbuffer::add_unique_special( const overmap_special_id &id )
{
    if( contains_unique_special( id ) ) {
        debugmsg( "Globally unique overmap special placed more than once: %s", id.str() );
    }
    placed_unique_specials.emplace( id );
}

bool overmapbuffer::contains_unique_special( const overmap_special_id &id ) const
{
    return placed_unique_specials.find( id ) != placed_unique_specials.end();
}

static omt_find_params assign_params(
    const std::string &type, int const radius, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    omt_find_params params;
    std::vector<std::pair<std::string, ot_match_type>> temp_types;
    std::pair<std::string, ot_match_type> temp_pair;
    temp_pair.first = type;
    temp_pair.second = match_type;
    temp_types.push_back( temp_pair );
    params.types = temp_types;
    params.search_range = radius;
    params.must_see = must_be_seen;
    params.existing_only = existing_overmaps_only;
    params.om_special = om_special;
    return params;
}

bool overmapbuffer::is_findable_location( const tripoint_abs_omt &location,
        const omt_find_params &params )
{
    bool type_matches = false;
    if( params.existing_only ) {
        for( const std::pair<std::string, ot_match_type> &elem : params.types ) {
            type_matches = check_ot_existing( elem.first, elem.second, location );
            if( type_matches ) {
                break;
            }
        }
    } else {
        for( const std::pair<std::string, ot_match_type> &elem : params.types ) {
            type_matches = check_ot( elem.first, elem.second, location );
            if( type_matches ) {
                break;
            }
        }
    }
    if( !type_matches ) {
        return false;
    }

    if( params.must_see && seen( location ) == om_vision_level::unseen ) {
        return false;
    }
    if( params.cant_see && seen( location ) != om_vision_level::unseen ) {
        return false;
    }

    if( params.om_special ) {
        bool meets_om_special = false;
        if( params.existing_only ) {
            meets_om_special = check_overmap_special_type_existing( *params.om_special, location );
        } else {
            meets_om_special = check_overmap_special_type( *params.om_special, location );
        }
        if( !meets_om_special ) {
            return false;
        }
    }

    return true;
}

tripoint_abs_omt overmapbuffer::find_closest(
    const tripoint_abs_omt &origin, const std::string &type, int const radius, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    const omt_find_params params = assign_params( type, radius, must_be_seen, match_type,
                                   existing_overmaps_only, om_special );
    return find_closest( origin, params );
}

tripoint_abs_omt overmapbuffer::find_closest( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    // Check the origin before searching adjacent tiles!
    if( params.min_distance == 0 && is_findable_location( origin, params ) ) {
        return origin;
    }

    // By default search overmaps within a radius of 4,
    // i.e. C = current overmap, X = overmaps searched:
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXCXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    //
    // See overmap::place_specials for how we attempt to insure specials are placed within this
    // range.  The actual number is 5 because 1 covers the current overmap,
    // and each additional one expends the search to the next concentric circle of overmaps.
    const int min_dist = params.min_distance;
    const int max_dist = params.search_range ? params.search_range : OMAPX * 5;

    std::vector<tripoint_abs_omt> result;
    int found_dist = std::numeric_limits<int>::max();

    // If we're looking for an existing special we can make use of the OM's map of points with specials rather
    // than searching the whole OM.
    if( params.om_special.has_value() ) {
        const int om_range = max_dist / OMAPX + 1; // +1 because we may be close to OM borders.
        const tripoint_abs_om center = coords::project_to<coords::om>( origin );
        const overmap_special_id special_id = params.om_special.value();

        for( int i = 0; i <= om_range; i++ ) {
            for( const point_abs_om &om : closest_points_first( center.xy(), i, i ) ) {
                if( has( om ) ) {
                    overmap &om_data = get( om );
                    point_abs_omt om_base = coords::project_to<coords::omt>( om );

                    for( auto &element : om_data.overmap_special_placements ) {
                        if( element.second == special_id ) {
                            const tripoint_abs_omt loc = om_base + element.first.raw();
                            if( is_findable_location( loc, params ) ) {
                                const int dist_xy = square_dist( origin.xy(), loc.xy() );

                                if( dist_xy >= min_dist && dist_xy < max_dist ) {
                                    result.push_back( loc );
                                }
                            }
                        }
                    }
                }
            }

            if( !result.empty() ) {
                tripoint_abs_omt result_pos = result.front();
                int found_dist = square_dist( origin.xy(), result_pos.xy() );

                for( const tripoint_abs_omt &loc : result ) {
                    const int dist_xy = square_dist( origin.xy(), loc.xy() );

                    if( dist_xy < found_dist ) {
                        result_pos = loc;
                        found_dist = dist_xy;
                    }
                }

                // Note that this logic is less fancy than the non special one below. Here we just
                // return the first position with the shortest distance found in the unsorted map,
                // rather than collecting all positions with an equal distance and randomly select
                // one. The assumption is that an unsorted map provides the random element, while
                // the logic below removes the search order bias that would occur otherwise.
                return result_pos;
            }
        }

        return tripoint_abs_omt::invalid;
    } else {

        for( const point_abs_omt &loc_xy : closest_points_first( origin.xy(), min_dist, max_dist ) ) {
            const int dist_xy = square_dist( origin.xy(), loc_xy );

            if( found_dist < dist_xy ) {
                break;
            }

            for( int z = params.min_z; z <= params.max_z; z++ ) {
                const tripoint_abs_omt loc( loc_xy, z );
                const int dist = square_dist( origin, loc );

                if( found_dist < dist ) {
                    continue;
                }

                if( is_findable_location( loc, params ) ) {
                    found_dist = dist;
                    result.push_back( loc );
                }
            }
        }

        return random_entry( result, tripoint_abs_omt::invalid );
    }
}

tripoint_abs_omt overmapbuffer::find_existing_globally_unique( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    // Should only be called if the target is present in the set of placed globally unique specials.

    //TODO: Update the globally unique set to contain positions and add code here
    // to return that position and only fall through to the search code below if the position is
    // invalid (because the entry is converted from an earlier version where the position wasn't
    // recorded).
    const tripoint_abs_om center = coords::project_to<coords::om>( origin );

    // Very long range which will take forever if filled. Max is an arbitrary number.
    const overmap_special_id special_id = params.om_special.value();
    for( point_abs_om om : closest_points_first( center.xy(), 0, 100 ) ) {
        if( has( om ) ) {
            overmap &om_data = get( om );
            point_abs_omt om_base = coords::project_to<coords::omt>( om );

            for( auto &element : om_data.overmap_special_placements ) {
                if( element.second == special_id ) {
                    const tripoint_abs_omt loc = om_base + element.first.raw();
                    if( is_findable_location( loc, params ) ) {
                        return loc;
                    }
                }
            }
        }
    }

    return tripoint_abs_omt::invalid;
}

std::vector<tripoint_abs_omt> overmapbuffer::find_all( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    std::vector<tripoint_abs_omt> result;
    // dist == 0 means search a whole overmap diameter.
    const int min_dist = params.min_distance;
    const int max_dist = params.search_range ? params.search_range : OMAPX;

    // If we're looking for an existing special we can make use of the OM's map of points with specials rather
    // than searching the whole OM.
    if( params.om_special.has_value() ) {
        const int om_min_range = min_dist / OMAPX;
        const int om_max_range = max_dist / OMAPX + 1; // +1 because we may be close to OM borders.
        const tripoint_abs_om center = coords::project_to<coords::om>( origin );
        const overmap_special_id special_id = params.om_special.value();

        for( const point_abs_om &om : closest_points_first( center.xy(), om_min_range, om_max_range ) ) {
            if( has( om ) ) {
                overmap &om_data = get( om );
                point_abs_omt om_base = coords::project_to<coords::omt>( om );

                for( auto &element : om_data.overmap_special_placements ) {
                    if( element.second == special_id ) {
                        const tripoint_abs_omt loc = om_base + element.first.raw();
                        if( is_findable_location( loc, params ) ) {
                            const int dist_xy = square_dist( origin.xy(), loc.xy() );

                            if( dist_xy >= min_dist && dist_xy < max_dist ) {
                                result.push_back( loc );
                            }
                        }
                    }
                }
            }
        }
    } else {
        for( const tripoint_abs_omt &loc : closest_points_first( origin, min_dist, max_dist ) ) {
            if( is_findable_location( loc, params ) ) {
                result.push_back( loc );
            }
        }
    }

    return result;
}

std::vector<tripoint_abs_omt> overmapbuffer::find_all(
    const tripoint_abs_omt &origin, const std::string &type, int dist, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    const omt_find_params params = assign_params( type, dist, must_be_seen, match_type,
                                   existing_overmaps_only, om_special );
    return find_all( origin, params );
}

tripoint_abs_omt overmapbuffer::find_random( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    return random_entry( find_all( origin, params ), tripoint_abs_omt::invalid );
}

tripoint_abs_omt overmapbuffer::find_random(
    const tripoint_abs_omt &origin, const std::string &type, int dist, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    const omt_find_params params = assign_params( type, dist, must_be_seen, match_type,
                                   existing_overmaps_only, om_special );
    return find_random( origin, params );
}

shared_ptr_fast<npc> overmapbuffer::find_npc( character_id id )
{
    for( auto &it : overmaps ) {
        if( auto p = it.second->find_npc( id ) ) {
            return p;
        }
    }
    return nullptr;
}

void overmapbuffer::foreach_npc( const std::function<void( npc & )> &callback )
{
    for( auto &it : overmaps ) {
        for( auto &guy : it.second->npcs ) {
            callback( *guy );
        }
    }
}

shared_ptr_fast<npc> overmapbuffer::find_npc_by_unique_id( const std::string &unique_id )
{
    point_abs_om loc = g->get_unique_npc_location( unique_id );
    return get( loc ).find_npc_by_unique_id( unique_id );
}

std::optional<basecamp *> overmapbuffer::find_camp( const point_abs_omt &p )
{
    for( auto &it : overmaps ) {
        const point_abs_omt p2( p );
        for( int x2 = p2.x() - 3; x2 < p2.x() + 3; x2++ ) {
            for( int y2 = p2.y() - 3; y2 < p2.y() + 3; y2++ ) {
                if( std::optional<basecamp *> camp = it.second->find_camp( point_abs_omt( x2, y2 ) ) ) {
                    return camp;
                }
            }
        }
    }
    return std::nullopt;
}

void overmapbuffer::insert_npc( const shared_ptr_fast<npc> &who )
{
    cata_assert( who );
    const tripoint_abs_omt npc_omt_pos = who->pos_abs_omt();
    const point_abs_om npc_om_pos = project_to<coords::om>( npc_omt_pos.xy() );
    get( npc_om_pos ).insert_npc( who );
}

shared_ptr_fast<npc> overmapbuffer::remove_npc( const character_id &id )
{
    for( auto &it : overmaps ) {
        if( auto p = it.second->erase_npc( id ) ) {
            return p;
        }
    }
    debugmsg( "overmapbuffer::remove_npc: NPC (%d) not found.", id.get_value() );
    return nullptr;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_npcs_near_player( int radius )
{
    return get_npcs_near( get_player_character().pos_abs_sm(), radius );
}

std::vector<overmap *> overmapbuffer::get_overmaps_near( const tripoint_abs_sm &location,
        const int radius )
{
    return get_overmaps_near( location.xy(), radius );
}

std::vector<overmap *> overmapbuffer::get_overmaps_near( const point_abs_sm &p, const int radius )
{
    // Grab the corners of a square around the target location at distance radius.
    // Convert to overmap coordinates and iterate from the minimum to the maximum.
    const point_abs_om start = project_to<coords::om>( p + point( -radius, -radius ) );
    const point_abs_om end = project_to<coords::om>( p + point( radius, radius ) );
    const point_rel_om offset = end - start;

    std::vector<overmap *> result;
    result.reserve( static_cast<size_t>( offset.x() + 1 ) * static_cast<size_t>( offset.y() + 1 ) );

    for( int x = start.x(); x <= end.x(); ++x ) {
        for( int y = start.y(); y <= end.y(); ++y ) {
            if( overmap *existing_om = get_existing( point_abs_om( x, y ) ) ) {
                result.emplace_back( existing_om );
            }
        }
    }

    // Sort the resulting overmaps so that the closest ones are first.
    const point_abs_om center = project_to<coords::om>( p );
    std::sort( result.begin(), result.end(), [&center]( const overmap * lhs,
    const overmap * rhs ) {
        return trig_dist( center, lhs->pos() ) < trig_dist( center, rhs->pos() );
    } );

    return result;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_companion_mission_npcs( int range )
{
    std::vector<shared_ptr_fast<npc>> available;
    // TODO: this is an arbitrary radius, replace with something sane.
    for( const auto &guy : get_npcs_near_player( range ) ) {
        if( guy->has_companion_mission() ) {
            available.push_back( guy );
        }
    }
    return available;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_npcs_near( const tripoint_abs_sm &p,
                               int radius )
{
    std::vector<shared_ptr_fast<npc>> result;
    for( overmap *&it : get_overmaps_near( p.xy(), radius ) ) {
        auto temp = it->get_npcs( [&]( const npc & guy ) {
            // Global position of NPC, in submap coordinates
            const tripoint_abs_sm pos = guy.pos_abs_sm();
            return square_dist( p.xy(), pos.xy() ) <= radius;
        } );
        result.insert( result.end(), temp.begin(), temp.end() );
    }
    return result;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_npcs_near_omt( const tripoint_abs_omt &p,
                               int radius )
{
    std::vector<shared_ptr_fast<npc>> result;
    for( overmap *&it : get_overmaps_near( project_to<coords::sm>( p.xy() ), radius ) ) {
        auto temp = it->get_npcs( [&]( const npc & guy ) {
            // Global position of NPC, in submap coordinates
            tripoint_abs_omt pos = guy.pos_abs_omt();
            return square_dist( p.xy(), pos.xy() ) <= radius;
        } );
        result.insert( result.end(), temp.begin(), temp.end() );
    }
    return result;
}

static radio_tower_reference create_radio_tower_reference( const overmap &om, radio_tower &t,
        const tripoint_abs_sm &center )
{
    // global submap coordinates, same as center is
    const point_abs_sm pos = project_combine( om.pos(), t.pos );
    const int strength = t.strength - rl_dist( tripoint_abs_sm( pos, 0 ), center );
    return radio_tower_reference{ &t, pos, strength };
}

radio_tower_reference overmapbuffer::find_radio_station( const int frequency )
{
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    for( overmap *&om : get_overmaps_near( center, RADIO_MAX_STRENGTH ) ) {
        for( radio_tower &tower : om->radios ) {
            const radio_tower_reference rref = create_radio_tower_reference( *om, tower, center );
            if( rref.signal_strength > 0 && tower.frequency == frequency ) {
                return rref;
            }
        }
    }
    return radio_tower_reference{ nullptr, point_abs_sm(), 0 };
}

std::vector<radio_tower_reference> overmapbuffer::find_all_radio_stations()
{
    std::vector<radio_tower_reference> result;
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    // perceived signal strength is distance (in submaps) - signal strength, so towers
    // further than RADIO_MAX_STRENGTH submaps away can never be received at all.
    const int radius = RADIO_MAX_STRENGTH;
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        for( radio_tower &tower : om->radios ) {
            const radio_tower_reference rref = create_radio_tower_reference( *om, tower, center );
            if( rref.signal_strength > 0 ) {
                result.push_back( rref );
            }
        }
    }
    return result;
}

std::vector<camp_reference> overmapbuffer::get_camps_near( const tripoint_abs_sm &location,
        int radius )
{
    std::vector<camp_reference> result;
    for( overmap *om : get_overmaps_near( location, radius ) ) {
        result.reserve( result.size() + om->camps.size() );
        std::transform( om->camps.begin(), om->camps.end(), std::back_inserter( result ),
        [&]( basecamp & element ) {
            const tripoint_abs_omt camp_pt = element.camp_omt_pos();
            const tripoint_abs_sm camp_sm = project_to<coords::sm>( camp_pt );
            const int distance = rl_dist( camp_sm, location );

            return camp_reference{ &element, camp_sm, distance };
        } );
    }
    std::sort( result.begin(), result.end(), []( const camp_reference & lhs,
    const camp_reference & rhs ) {
        return lhs.get_distance_from_bounds() < rhs.get_distance_from_bounds();
    } );
    return result;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_overmap_npcs()
{
    std::vector<shared_ptr_fast<npc>> result;
    for( auto &om : overmaps ) {
        const overmap &overmap = *om.second;
        for( const auto &guy : overmap.npcs ) {
            result.push_back( guy );
        }
    }
    return result;
}

std::vector<city_reference> overmapbuffer::get_cities_near( const tripoint_abs_sm &location,
        int radius )
{
    std::vector<city_reference> result;

    for( overmap *om : get_overmaps_near( location, radius ) ) {
        result.reserve( result.size() + om->cities.size() );
        std::transform( om->cities.begin(), om->cities.end(), std::back_inserter( result ),
        [&]( city & element ) {
            const auto rel_pos_city = project_to<coords::sm>( element.pos );
            const tripoint_abs_sm abs_pos_city =
                tripoint_abs_sm( project_combine( om->pos(), rel_pos_city ), 0 );
            const int distance = rl_dist( abs_pos_city, location );

            return city_reference{ &element, abs_pos_city, distance };
        } );
    }

    std::sort( result.begin(), result.end(), []( const city_reference & lhs,
    const city_reference & rhs ) {
        return lhs.get_distance_from_bounds() < rhs.get_distance_from_bounds();
    } );

    return result;
}

city_reference overmapbuffer::closest_city( const tripoint_abs_sm &center )
{
    const auto cities = get_cities_near( center, omt_to_sm_copy( OMAPX ) );

    if( !cities.empty() ) {
        return cities.front();
    }

    return city_reference::invalid;
}

city_reference overmapbuffer::closest_known_city( const tripoint_abs_sm &center )
{
    const auto cities = get_cities_near( center, omt_to_sm_copy( OMAPX ) );
    const auto it = std::find_if( cities.begin(), cities.end(),
    [this]( const city_reference & elem ) {
        const tripoint_abs_omt p = project_to<coords::omt>( elem.abs_sm_pos );
        return seen_more_than( p, om_vision_level::outlines );
    } );

    if( it != cities.end() ) {
        return *it;
    }

    return city_reference::invalid;
}

std::string overmapbuffer::get_description_at( const tripoint_abs_sm &where )
{
    const oter_id oter = ter( project_to<coords::omt>( where ) );
    om_vision_level vision = seen( project_to<coords::omt>( where ) );
    nc_color ter_color = oter->get_color( vision );
    std::string ter_name = colorize( oter->get_name( vision ), ter_color );
    if( oter->blends_adjacent( vision ) ) {
        oter_vision::blended_omt blended = oter_vision::get_blended_omt_info(
                                               project_to<coords::omt>( where ), vision );
        ter_color = blended.color;
        ter_name = colorize( blended.name, ter_color );
    }

    if( where.z() != 0 ) {
        return ter_name;
    }

    const city_reference closest_cref = closest_known_city( where );

    if( !closest_cref ) {
        return ter_name + "\n" + get_origin( oter->get_type_id()->src );
    }

    const struct city &closest_city = *closest_cref.city;
    const std::string closest_city_name = colorize( closest_city.name, c_yellow );
    const direction dir = direction_from( closest_cref.abs_sm_pos, where );
    const std::string dir_name = colorize( direction_name( dir ), c_light_gray );

    const int sm_size = omt_to_sm_copy( closest_cref.city->size );
    const int sm_dist = closest_cref.distance;

    //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
    std::string format_string = pgettext( "terrain description", "%1$s %2$s from %3$s" );
    if( sm_dist <= 3 * sm_size / 4 ) {
        if( sm_size >= 16 ) {
            // The city is big enough to be split in districts.
            if( sm_dist <= sm_size / 4 ) {
                //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
                format_string = pgettext( "terrain description", "%1$s in central %3$s" );
            } else {
                //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
                format_string = pgettext( "terrain description", "%1$s in %2$s %3$s" );
            }
        } else {
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s in %3$s" );
        }
    } else if( sm_dist <= sm_size ) {
        if( sm_size >= 8 ) {
            // The city is big enough to have outskirts.
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s on the %2$s outskirts of %3$s" );
        } else {
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s in %3$s" );
        }
    }

    format_string += "\n" + get_origin( oter->get_type_id()->src );

    return string_format( format_string, ter_name, dir_name, closest_city_name );
}

void overmapbuffer::spawn_monster( const tripoint_abs_sm &p, bool spawn_nonlocal )
{
    point_abs_om omp;
    tripoint_om_sm current_submap_loc;
    std::tie( omp, current_submap_loc ) = project_remain<coords::om>( p );
    overmap &om = get( omp );
    auto monster_bucket = om.monster_map.equal_range( current_submap_loc );
    std::for_each( monster_bucket.first, monster_bucket.second,
    [&]( std::pair<const tripoint_om_sm, monster> &monster_entry ) {
        monster &this_monster = monster_entry.second;
        map &here = get_map();
        const tripoint_bub_ms local = this_monster.pos_bub( here );
        // The monster position must be local to the main map when added to the game
        if( !spawn_nonlocal ) {
            cata_assert( here.inbounds( local ) );
        }
        monster *const placed = g->place_critter_around( make_shared_fast<monster>( this_monster ),
                                local, 0, true );
        if( placed ) {
            placed->on_load();
        }
    } );
    om.monster_map.erase( current_submap_loc );
}

void overmapbuffer::despawn_monster( const monster &critter )
{
    // Get the overmap coordinates and get the overmap, sm is now local to that overmap
    point_abs_om omp;
    tripoint_om_sm sm;
    std::tie( omp, sm ) = project_remain<coords::om>( critter.pos_abs_sm() );
    overmap &om = get( omp );
    // Store the monster using coordinates local to the overmap

    if( critter.is_nemesis() ) {
        //if the monster is the 'hunted' trait's nemesis, it becomes an overmap horde
        om.place_nemesis( critter.pos_abs_omt() );
    } else {
        om.monster_map.insert( std::make_pair( sm, critter ) );
    }
}

overmapbuffer::t_notes_vector overmapbuffer::get_notes( int z, std::string_view pattern )
{
    t_notes_vector result;
    for( auto &it : overmaps ) {
        const overmap &om = *it.second;
        for( int i = 0; i < OMAPX; i++ ) {
            for( int j = 0; j < OMAPY; j++ ) {
                tripoint_om_omt p( i, j, z );
                const std::string &note = om.note( p );
                if( note.empty() ) {
                    continue;
                }
                if( !lcmatch( note, pattern ) ) {
                    // pattern not found in note text
                    continue;
                }
                result.emplace_back(
                    project_combine( om.pos(), p.xy() ),
                    om.note( p )
                );
            }
        }
    }
    return result;
}

overmapbuffer::t_extras_vector overmapbuffer::get_extras( int z, std::string_view pattern )
{
    overmapbuffer::t_extras_vector result;
    for( auto &it : overmaps ) {
        const overmap &om = *it.second;
        for( int i = 0; i < OMAPX; i++ ) {
            for( int j = 0; j < OMAPY; j++ ) {
                tripoint_om_omt p( i, j, z );
                const map_extra_id &extra = om.extra( p );
                if( extra.is_null() ) {
                    continue;
                }
                const std::string &extra_text = extra.c_str();
                if( !lcmatch( extra_text, pattern ) ) {
                    // pattern not found in note text
                    continue;
                }
                result.emplace_back(
                    project_combine( om.pos(), p.xy() ),
                    om.extra( p )
                );
            }
        }
    }
    return result;
}

bool overmapbuffer::is_safe( const tripoint_abs_omt &p )
{
    for( mongroup *&mongrp : monsters_at( p ) ) {
        if( !mongrp->is_safe() ) {
            return false;
        }
    }
    return true;
}

bool overmapbuffer::is_in_city( const tripoint_abs_omt &p )
{
    point_abs_om overmap_pos;
    tripoint_om_omt potential_city_tile;
    std::tie( overmap_pos, potential_city_tile ) = project_remain<coords::om>( p );
    overmap &target_overmap = get( overmap_pos );
    return target_overmap.is_in_city( potential_city_tile );
}

std::optional<std::vector<tripoint_abs_omt>> overmapbuffer::place_special(
            const overmap_special &special, const tripoint_abs_omt &origin, om_direction::type dir,
            const bool must_be_unexplored, const bool force )
{
    const overmap_with_local_coords om_loc = get_om_global( origin );

    // Only place this special if we can actually place it per its criteria, or we're forcing
    // the placement, which is mostly a debug behavior, since a forced placement may not function
    // correctly (e.g. won't check correct underlying terrain).

    if( om_loc.om->can_place_special(
            special, om_loc.local, dir, must_be_unexplored ) || force ) {
        // Get the closest city that is within the overmap because
        // all of the overmap generation functions only function within
        // the single overmap. If future generation is hoisted up to the
        // buffer to spawn overmaps, then this can also be changed accordingly.
        const city c = om_loc.om->get_nearest_city( om_loc.local );
        std::vector<tripoint_abs_omt> result;
        for( const tripoint_om_omt &p : om_loc.om->place_special(
                 special, om_loc.local, dir, c, must_be_unexplored, force ) ) {
            result.push_back( project_combine( om_loc.om->pos(), p ) );
        }
        return result;
    }
    return std::nullopt;
}

bool overmapbuffer::place_special( const overmap_special_id &special_id,
                                   const tripoint_abs_omt &center, int radius )
{
    // First find the requested special. If it doesn't exist, we're done here.
    bool found = false;
    overmap_special special;
    for( const overmap_special &elem : overmap_specials::get_all() ) {
        if( elem.id == special_id ) {
            special = elem;
            found = true;
            break;
        }
    }
    if( !found ) {
        return false;
    }

    // Force our special to occur just once when we're spawning it here.
    special.force_one_occurrence();

    // If our longest side is greater than the OMSPEC_FREQ, just use that instead.
    const int longest_side = std::min( special.longest_side(), OMSPEC_FREQ );

    // Predefine our sectors to search in.
    om_special_sectors sectors = get_sectors( longest_side );

    // Get all of the overmaps within the defined radius of the center.
    for( overmap * const &om : get_overmaps_near(
             project_to<coords::sm>( center ), omt_to_sm_copy( radius ) ) ) {

        // Build an overmap_special_batch for the special on this overmap.
        std::vector<const overmap_special *> specials;
        specials.push_back( &special );
        overmap_special_batch batch( om->pos(), specials );

        // Filter the sectors to those which are in in range of our center point, so
        // that we don't end up creating specials in areas that are outside of our radius,
        // since the whole point is to create a special that is within the parameters.
        std::vector<point_om_omt> sector_points_in_range;
        std::copy_if( sectors.sectors.begin(), sectors.sectors.end(),
        std::back_inserter( sector_points_in_range ), [&]( point_om_omt & p ) {
            const point_abs_omt global_sector_point = project_combine( om->pos(), p );
            // We'll include this sector if it's within our radius. We reduce the radius by
            // the length of the longest side of our special so that we don't end up in a
            // scenario where one overmap terrain of the special is within the radius but the
            // rest of it is outside the radius (due to size, rotation, etc), which would
            // then result in us placing the special but then not finding it later if we
            // search using the same radius value we used in placing it.
            return square_dist( global_sector_point, center.xy() ) <= radius - longest_side;
        } );
        om_special_sectors sectors_in_range {sector_points_in_range, sectors.sector_width};

        // Attempt to place the specials using our batch and sectors. We
        // require they be placed in unexplored terrain right now.
        om->place_specials_pass( batch, sectors_in_range, true, true );

        // The place special pass will erase specials that have reached their
        // maximum number of instances so first check if its been erased.
        if( batch.empty() ) {
            return true;
        }

        // Hasn't been erased, so lets check placement counts.
        for( const overmap_special_placement &special_placement : batch ) {
            if( special_placement.instances_placed > 0 ) {
                // It was placed, lets get outta here.
                return true;
            }
        }
    }

    // If we got this far, we've failed to make the placement.
    return false;
}


namespace
{
// Conservative whitelist: do not send scavengers into authored facilities, quest
// sites, special houses, deep water, or underground areas.
bool immersion_ordinary_site( const oter_id &terrain )
{
    const std::string id = terrain->get_type_id().str();
    return immersion_life::custom_visit( id ) || ( id.size() == 8 && id.compare( 0, 6, "house_" ) == 0 &&
             id[6] >= '0' && id[6] <= '9' && id[7] >= '0' && id[7] <= '9' ) ||
           id == "s_grocery" || id == "s_grocery_1" || id == "s_pharm" ||
           id == "s_pharm_1" || id == "s_gas_1" || id == "s_gas_rural" ||
           id == "s_hardware" || id == "s_hardware_1" ||
           id == "cabin" || id == "cabin_1" || id == "cabin_2";
}

// Population seeding is more restrictive than picking a scavenging target.
// Unique mod locations, laboratories, stores and military/authored sites are
// never converted into a starting survivor home by this system.
bool immersion_initial_home_site( const oter_id &terrain )
{
    const std::string id = terrain->get_type_id().str();
    return ( id.size() == 8 && id.compare( 0, 6, "house_" ) == 0 &&
             id[6] >= '0' && id[6] <= '9' && id[7] >= '0' && id[7] <= '9' ) ||
           id == "cabin" || id == "cabin_1" || id == "cabin_2";
}

bool immersion_walkable( const oter_id &terrain )
{
    switch( terrain->get_travel_cost_type() ) {
        case oter_travel_cost_type::road:
        case oter_travel_cost_type::dirt_road:
        case oter_travel_cost_type::field:
        case oter_travel_cost_type::trail:
        case oter_travel_cost_type::shore:
        case oter_travel_cost_type::forest:
            return true;
        default:
            return immersion_ordinary_site( terrain );
    }
}

bool immersion_independent( const npc &who, bool local = false )
{
    return who.get_fac_id().str().compare( 0, 5, "solo_" ) == 0 &&
           ( local || !who.get_known_to_u() ) && who.get_unique_id().empty() &&
           !who.is_player_ally() && !who.is_following() &&
           immersion_autonomy::independent_attitude( who.is_enemy(), who.get_attitude() == NPCATT_KILL ) &&
           !who.is_shopkeeper() && !who.has_companion_mission() &&
           !who.assigned_camp && who.chatbin.missions_assigned.empty() &&
           !who.marked_for_death && !who.is_dead_state() && !who.is_hallucination() &&
           ( who.mission == NPC_MISSION_NULL || who.mission == NPC_MISSION_TRAVELLING ||
             ( who.mission == NPC_MISSION_ACTIVITY &&
               ( ( who.maybe_get_value( immersion_living_world::study_key ) &&
                   who.activity.id() == activity_id( "ACT_READ" ) &&
                   immersion_living_world::marked_study( who.activity.str_values ) ) ||
                 ( local && who.maybe_get_value( immersion_autonomy::activity_key ) ) ) &&
               ( who.get_previous_mission() == NPC_MISSION_NULL ||
                 who.get_previous_mission() == NPC_MISSION_TRAVELLING ) ) );
}

bool immersion_common_loot( const item &it )
{
    const std::string id = it.typeId().str();
    return it.mission_id < 0 && it.get_owner().is_null() &&
           it.get_old_owner().is_null() && !it.has_flag( flag_id( "MISSION_ITEM" ) ) &&
           ( !it.count_by_charges() || ( it.charges > 0 && it.charges <= 4 ) ) &&
           ( id == "can_beans" || id == "can_corn" || id == "crackers" ||
             id == "granola" || id == "aspirin" || id == "bandages" ||
             ( immersion_life::packaged_drink( it ) &&
               it.all_items_top().front()->typeId() == itype_id( "water_clean" ) ) );
}

bool immersion_near_player( const tripoint_abs_omt &pos, const tripoint_abs_omt &player )
{
    return rl_dist( pos.xy(), player.xy() ) <= 5 || get_map().inbounds( pos );
}
} // namespace

// Only real independent NPCs are eligible. Hostility is intentionally not a
// filter, but player allies, authored NPCs and mission participants are protected.
static bool survivor_radio_eligible( const npc &who )
{
    // Local specialist contacts are only admitted while actually present and
    // eligible for local duties; never reserve a meetup or move an authored NPC.
    if( who.is_active() && ( immersion_life::specialist_resident( who ) ||
        immersion_life::shelter_resident( who ) ) &&
        overmap_buffer.immersion_local_routines_allowed( who ) ) {
        return true;
    }
    return who.get_fac_id().str().compare( 0, 5, "solo_" ) == 0 &&
           who.get_unique_id().empty() && !who.is_player_ally() && !who.is_following() &&
           !who.is_shopkeeper() && !who.has_companion_mission() && !who.assigned_camp &&
           who.chatbin.missions_assigned.empty() && !who.marked_for_death &&
           !who.is_dead_state() && !who.is_hallucination() &&
           ( who.mission == NPC_MISSION_NULL || who.mission == NPC_MISSION_TRAVELLING ||
             ( who.is_active() && who.mission == NPC_MISSION_ACTIVITY &&
               ( ( who.maybe_get_value( immersion_living_world::study_key ) &&
                   who.activity.id() == activity_id( "ACT_READ" ) &&
                   immersion_living_world::marked_study( who.activity.str_values ) ) ||
                 immersion_autonomy::marked_activity( who ) ) &&
               ( who.get_previous_mission() == NPC_MISSION_NULL ||
                 who.get_previous_mission() == NPC_MISSION_TRAVELLING ) ) );
}

// Broadcasting does not authorize travel, chores, recruitment or mission changes.
static const char *survivor_broadcast_rejection( const npc &who, const tripoint_abs_omt &player )
{
    if( !who.getID().is_valid() || who.marked_for_death || who.is_dead_state() ||
        who.is_hallucination() || who.is_fake() ) {
        return "invalid/dead";
    }
    if( who.has_companion_mission() ) {
        return "away on companion mission";
    }
    if( who.get_attitude() == NPCATT_FOLLOW ) {
        return "following player";
    }
    if( who.pos_abs_omt().z() < -1 ||
        !immersion_survivor_radio::in_contact_range(
            rl_dist( who.pos_abs_omt().xy(), player.xy() ), who.pos_abs_omt().z() - player.z() ) ) {
        return "out of reception range";
    }
    if( who.is_active() && who.in_sleep_state() ) {
        return "asleep";
    }
    return nullptr;
}

std::string overmapbuffer::survivor_radio_diagnostics( time_point now,
        const tripoint_abs_omt &player ) const
{
    using namespace immersion_survivor_radio;
    const point_abs_om region = project_to<coords::om>( player.xy() );
    std::map<std::string, int> rejected;
    std::set<character_id> seen;
    std::string names;
    int eligible = 0;
    int loaded = 0;
    for( int dy = -1; dy <= 1; ++dy ) {
        for( int dx = -1; dx <= 1; ++dx ) {
            const auto om = overmaps.find( region + point( dx, dy ) );
            if( om == overmaps.end() ) {
                continue;
            }
            ++loaded;
            for( const auto &who : om->second->get_npcs() ) {
                if( !who || !seen.insert( who->getID() ).second ) {
                    continue;
                }
                if( const char *reason = survivor_broadcast_rejection( *who, player ) ) {
                    ++rejected[reason];
                } else {
                    ++eligible;
                    if( eligible <= 10 ) {
                        names += "\n  " + who->get_name();
                    }
                }
            }
        }
    }
    const int elapsed = to_minutes<int>( now - calendar::turn_zero );
    const int slot = elapsed < 0 ? -1 : open_slot( elapsed / minutes_per_day,
                     elapsed % minutes_per_day );
    std::string result = string_format( "Survivor network: %s\nLoaded overmaps: %d/9\n"
                         "Reachable contacts: %d (range %d OMT)\n"
                         "Live slot: %s; urgent poll every %d minutes\nLast attempt: %s",
                         get_option<bool>( "IMM_SURVIVOR_NETWORK" ) && player.z() >= -1 ?
                         "enabled" : "disabled or underground", loaded, eligible, contact_range,
                         slot >= 0 && slot > survivor_radio_last_slot ? "open" : "closed",
                         poll_minutes, survivor_radio_status.empty() ? "none" : survivor_radio_status );
    for( const auto &entry : rejected ) {
        result += string_format( "\nRejected (%s): %d", entry.first, entry.second );
    }
    if( !names.empty() ) {
        result += "\nContacts (first 10):" + names;
    }
    return result;
}

bool overmapbuffer::survivor_radio_holding( const npc &who, time_point now ) const
{
    const auto found = survivor_radio_meetings.find( who.getID() );
    return found != survivor_radio_meetings.end() && found->second.until > now &&
           get_option<bool>( "IMM_SURVIVOR_NETWORK" ) && survivor_radio_eligible( who ) &&
           who.pos_abs_omt() == found->second.position && !who.is_active();
}

void overmapbuffer::receive_survivor_radio( time_point now, const tripoint_abs_omt &player )
{
    using namespace immersion_survivor_radio;
    // One successful regular message per slot, with bounded live retries. Urgent
    // polls never send routine chatter, and are rate-limited across all receivers.
    const int elapsed = to_minutes<int>( now - calendar::turn_zero );
    if( !get_option<bool>( "IMM_SURVIVOR_NETWORK" ) || elapsed < 0 ||
        ( now - calendar::turn_zero ) % 1_minutes != 0_turns || now <= survivor_radio_last ) {
        return;
    }
    const bool regular = regular_poll( elapsed, survivor_radio_last_slot );
    const int seconds = to_turn<int>( now );
    if( !regular && ( !urgent_poll( elapsed ) ||
                     !urgent_ready( survivor_radio_recent, seconds ) ) ) {
        return;
    }
    survivor_radio_last = now;
    survivor_radio_status = "No novel eligible report";
    for( auto it = survivor_radio_meetings.begin(); it != survivor_radio_meetings.end(); ) {
        if( it->second.until <= now ) {
            it = survivor_radio_meetings.erase( it );
        } else {
            ++it;
        }
    }
    // Handheld terrestrial reception does not penetrate deep underground.
    if( player.z() < -1 ) {
        survivor_radio_status = "Receiver too far underground";
        return;
    }
    const point_abs_om region = project_to<coords::om>( player.xy() );
    std::map<character_id, shared_ptr_fast<npc>> candidates;
    // Only already-loaded overmaps: no world generation or remote map loads.
    for( int dy = -1; dy <= 1; ++dy ) {
        for( int dx = -1; dx <= 1; ++dx ) {
            const auto found = overmaps.find( region + point( dx, dy ) );
            if( found == overmaps.end() ) {
                continue;
            }
            for( const auto &who : found->second->get_npcs() ) {
                if( who && !survivor_broadcast_rejection( *who, player ) ) {
                    candidates.emplace( who->getID(), who );
                }
            }
        }
    }
    if( candidates.empty() ) {
        survivor_radio_status = "No reachable eligible NPC in loaded overmaps";
        return;
    }
    std::vector<shared_ptr_fast<npc>> reachable;
    if( regular ) {
        // Keep ordinary contacts stable, refilling vacancies from actual survivors.
        if( survivor_radio_rosters.size() >= immersion_region_cap &&
            survivor_radio_rosters.count( region ) == 0 ) {
            survivor_radio_rosters.erase( survivor_radio_rosters.begin() );
        }
        auto &roster = survivor_radio_rosters[region];
        const size_t limit = roster_limit( region.x(), region.y() );
        roster.erase( std::remove_if( roster.begin(), roster.end(), [&]( character_id id ) {
            return candidates.count( id ) == 0;
        } ), roster.end() );
        std::vector<character_id> nearby;
        for( const auto &entry : candidates ) {
            if( std::find( roster.begin(), roster.end(), entry.first ) == roster.end() ) {
                nearby.push_back( entry.first );
            }
        }
        while( roster.size() < limit && !nearby.empty() ) {
            const size_t index = rng( 0, nearby.size() - 1 );
            roster.push_back( nearby[index] );
            nearby.erase( nearby.begin() + index );
        }
        for( character_id id : roster ) {
            reachable.push_back( candidates.at( id ) );
        }
    } else {
        // Urgent evidence can come from any reachable existing NPC.
        for( const auto &entry : candidates ) {
            reachable.push_back( entry.second );
        }
    }
    if( reachable.empty() ) {
        return;
    }
    const auto event_key = []( const immersion_life::event &e, int id ) {
        auto key = location_key( "event:" + std::to_string( static_cast<int>( e.kind ) ), e.x, e.y, e.z );
        if( e.kind == immersion_life::event_kind::evacuated || e.kind == immersion_life::event_kind::resettled ||
            e.kind == immersion_life::event_kind::left_shortage ) {
            return personal_key( key, id );
        }
        return key;
    };
    const auto pending_for = [&]( const std::vector<immersion_life::event> &events, int id ) {
        return immersion_life::next_report( events, seconds, [&]( const immersion_life::event &e ) {
            return ( regular || immersion_life::urgent_report( e.kind ) ) &&
                   !already_covered( survivor_radio_recent, event_key( e, id ), e.when, seconds ) &&
                   available( survivor_radio_recent, event_key( e, id ), seconds,
                              immersion_life::report_delay( e.kind ) );
        } );
    };
    // Try another real contact if a fallback observation would repeat. Give
    // critical memories global priority rather than randomly choosing a speaker.
    bool first_contact = true;
    while( !reachable.empty() ) {
        const bool may_invite = first_contact;
        first_contact = false;
        std::vector<shared_ptr_fast<npc>> best;
        int highest = 0;
        for( const auto &candidate : reachable ) {
            const auto events = immersion_life::observations( *candidate );
            const int pending = pending_for( events, candidate->getID().get_value() );
            const int rank = pending < 0 ? 0 : immersion_life::priority( events[pending].kind );
            if( rank > highest ) {
                best.clear();
                highest = rank;
            }
            if( rank == highest ) {
                best.push_back( candidate );
            }
        }
        if( !regular && highest == 0 ) {
            survivor_radio_status = "No new critical observation";
            return;
        }
        const auto chosen = random_entry( best );
        reachable.erase( std::remove_if( reachable.begin(), reachable.end(), [&]( const auto &candidate ) {
            return candidate->getID() == chosen->getID();
        } ), reachable.end() );
        npc &who = *chosen;
        tripoint_abs_omt location = who.pos_abs_omt();
        std::string report;
        std::string signature;
        const auto at = []( const std::string &kind, const tripoint_abs_omt &where ) {
            return location_key( kind, where.x(), where.y(), where.z() );
        };
        const auto novel = [&]( const std::string &key, int delay = landmark_delay ) {
            return available( survivor_radio_recent, key, seconds, delay );
        };
        const auto actor = immersion_actors.find( who.getID() );
        // A real NPC can intend to remain at its current position, never teleport.
        // Both native overmap movement and the living-world scheduler honor this
        // bounded pause, but active NPC AI, evacuation and missions take priority.
        if( regular && may_invite && highest < 4 && survivor_radio_eligible( who ) &&
            novel( "meet:" + std::to_string( who.getID().get_value() ), recent_lifetime ) &&
            one_in( 20 ) && !who.is_active() &&
            !who.maybe_get_value( "imm_evac_departure" ) && !who.maybe_get_value( "imm_evac_destination" ) &&
            !survivor_radio_holding( who, now ) &&
            survivor_radio_meetings.size() < immersion_actor_cap ) {
            const auto threat = immersion_settlements.find(
                                    actor == immersion_actors.end() ? location : actor->second.home );
            if( threat == immersion_settlements.end() || threat->second.evacuate_until <= now ) {
                const int hours = rng( 6, 48 );
                survivor_radio_meetings[who.getID()] = { location, now + hours * 1_hours };
                signature = "meet:" + std::to_string( who.getID().get_value() );
                report = string_format( _( "I'll try to stay here for %d hours. If you come by, announce yourself." ),
                                        hours );
            }
        }
        if( report.empty() ) {
            auto events = immersion_life::observations( who );
            const int pending = pending_for( events, who.getID().get_value() );
            if( pending >= 0 ) {
                auto &event = events[pending];
                location = tripoint_abs_omt( event.x, event.y, event.z );
                signature = event_key( event, who.getID().get_value() );
                using immersion_life::event_kind;
                switch( event.kind ) {
                    case event_kind::visited:
                        report = _( "Reached this area earlier. Haven't confirmed what's inside." ); break;
                    case event_kind::scavenged:
                        report = _( "Picked up supplies here earlier. No promises about what's left." ); break;
                    case event_kind::artifact_seen:
                        report = _( "Saw a badly distorted infected with strange growths. Keep your distance." ); break;
                    case event_kind::danger:
                        report = _( "Ran into trouble around here earlier. Stay alert." ); break;
                    case event_kind::returned:
                        report = _( "Made it back indoors after checking the surroundings." ); break;
                    case event_kind::shared:
                        report = _( "Shared some food with another survivor here." ); break;
                    case event_kind::community:
                        report = _( "I've been sheltering with another survivor around here." ); break;
                    case event_kind::arrived:
                        report = _( "Made it to shelter around here." ); break;
                    case event_kind::stored:
                        report = _( "Dropped off some of my carried supplies around here." ); break;
                    case event_kind::supplies_shared:
                        report = _( "Passed some spare supplies to another survivor here." ); break;
                    case event_kind::vehicle_seen:
                        report = _( "Checked a stationary vehicle around here. Can't promise it runs." ); break;
                    case event_kind::request_food:
                        report = _( "Running low on food I'm carrying. Keeping an eye out for more." ); break;
                    case event_kind::request_medicine:
                        report = _( "Short on medical supplies. Anyone have spares?" ); break;
                    case event_kind::request_tools:
                        report = _( "I could use some basic tools." ); break;
                    case event_kind::request_materials:
                        report = _( "Low on repair materials. Looking for more." ); break;
                    case event_kind::request_water:
                        report = _( "Running low on drinking water. Looking for a place to refill." ); break;
                    case event_kind::siege_near:
                        report = _( "Infected have been gathering near our shelter. Stay alert if you're coming this way." ); break;
                    case event_kind::settlement_shortage:
                        report = _( "We're running low on food at our shelter. Might have to leave if things don't improve." ); break;
                    case event_kind::evacuated:
                        report = _( "I've left the shelter because of the infected. Don't come looking for me there." ); break;
                    case event_kind::resettled:
                        report = _( "Reached another place to shelter. We'll see how long it lasts." ); break;
                    case event_kind::read_book:
                        report = _( "Managed to finish some reading while things were quiet." ); break;
                    case event_kind::expedition_departed:
                        report = _( "Heading out to look for supplies." ); break;
                    case event_kind::expedition_surveyed:
                        report = _( "Reached another area to look for supplies. Can't confirm what's available yet." ); break;
                    case event_kind::fabricated_supplies:
                        report = _( "Finished making some supplies at our shelter." ); break;
                    case event_kind::community_delivery:
                        report = _( "Brought some supplies back to our shared storage." ); break;
                    case event_kind::rebuilt:
                        report = _( "Managed to rebuild some damaged furniture at our shelter." ); break;
                    case event_kind::repaired:
                        report = _( "Managed to repair a piece of equipment." ); break;
                    case event_kind::prepared_food:
                        report = _( "Managed to prepare something to eat." ); break;
                    case event_kind::secured:
                        report = _( "Checked and secured an entrance to our shelter." ); break;
                    case event_kind::water_source:
                        report = _( "Found drinking water around here earlier. No promises about what's left." ); break;
                    case event_kind::settlement_water:
                        report = _( "Our shelter is running low on drinking water." ); break;
                    case event_kind::treated_survivor:
                        report = _( "Finished treating another survivor here. We're making do with what we have." ); break;
                    case event_kind::left_shortage:
                        report = _( "I left our shelter after supplies ran low. Don't count on finding me there." ); break;
                }
                event.reported = true;
                who.set_value( immersion_life::events_key, immersion_life::encode( events ) );
            }
        }
        if( !regular && report.empty() ) {
            continue;
        }
        // Only use actual visible entities from the active broadcaster's own view.
        // Never inspect unloaded interiors, inventories, or sealed containers.
        map &here = get_map();
        if( report.empty() && here.inbounds( location ) && who.is_active() ) {
            struct observation {
                tripoint_abs_omt where;
                std::string description;
                std::string key;
            };
            std::vector<observation> observations;
            for( const monster &mon : g->all_monsters() ) {
                if( !mon.is_hallucination() && !mon.is_dead_state() && mon.attitude_to( who ) == Creature::Attitude::HOSTILE &&
                    who.sees( here, mon ) && rl_dist( who.pos_bub(), mon.pos_bub() ) <= 12 ) {
                    const auto where = mon.pos_abs_omt();
                    const auto key = at( "creature", where );
                    if( novel( key, danger_delay ) ) {
                        observations.push_back( { where, mon.artifact_stage() ?
                                                  _( "Spotted a distorted infected with strange growths. Be careful." ) :
                                                  _( "Spotted a dangerous creature nearby. Be careful." ), key } );
                    }
                }
            }
            for( const tripoint_bub_ms &p : here.points_in_radius( who.pos_bub(), 5 ) ) {
                if( !here.inbounds( p ) || !who.sees( here, p ) ) {
                    continue;
                }
                const tripoint_abs_omt pos = project_to<coords::omt>( here.get_abs( p ) );
                if( here.veh_at( p ) ) {
                    const auto key = at( "vehicle", pos );
                    if( novel( key ) ) {
                        observations.push_back( { pos, _( "Saw a vehicle here. No idea if it runs." ), key } );
                    }
                }
                if( !here.has_flag( ter_furn_flag::TFLAG_SEALED, p ) && here.sees_some_items( p, who ) ) {
                    for( const item &it : here.i_at( p ) ) {
                        if( it.mission_id < 0 && it.get_owner().is_null() &&
                            ( it.is_food() || it.is_ammo() || it.is_tool() ) ) {
                            const auto key = at( "supplies", pos );
                            if( novel( key ) ) {
                                observations.push_back( { pos, _( "Saw some loose supplies here. Might not be there for long." ), key } );
                            }
                            break;
                        }
                    }
                }
            }
            if( who.maybe_get_value( immersion_living_world::study_key ) &&
                who.activity.id() == activity_id( "ACT_READ" ) &&
                immersion_living_world::marked_study( who.activity.str_values ) && one_in( 8 ) &&
                novel( at( "study", location ) ) ) {
                signature = at( "study", location );
                report = _( "Taking a little time to study while things are quiet." );
            }
            if( report.empty() && !observations.empty() && x_in_y( 2, 3 ) ) {
                const observation &seen = random_entry( observations );
                location = seen.where;
                report = seen.description;
                signature = seen.key;
            }
        }
        // Off-screen horde reports use actual group presence at the NPC's position,
        // not a randomized enemy, a guessed count or the contents of a distant map.
        if( report.empty() && !here.inbounds( location ) && novel( at( "horde", location ), danger_delay ) ) {
            for( const mongroup *group : monsters_at( location ) ) {
                if( group->horde && group->immersion_member_count() > 0 ) {
                    signature = at( "horde", location );
                    report = _( "Watch out for infected movement around here. I can't tell how many." );
                    break;
                }
            }
        }
        if( report.empty() ) {
            const auto om = overmaps.find( project_to<coords::om>( location.xy() ) );
            if( om == overmaps.end() ) {
                continue;
            }
            const auto terrain_at = [&]( const tripoint_abs_omt &p ) {
                const point_om_omt local = project_remain<coords::om>( p.xy() ).remainder;
                return om->second->ter( { local, p.z() } );
            };
            const auto landmark = []( const oter_id &terrain ) {
                return terrain->get_travel_cost_type() == oter_travel_cost_type::other &&
                       !terrain->is_water() && !terrain->is_wooded();
            };
            const tripoint_abs_omt speaker = location;
            oter_id terrain = terrain_at( speaker );
            // When a survivor is traveling on a road or through fields, prefer a
            // nearby real surface landmark over a report about another road tile.
            // Use the native overmap sight-cost rule without any calls that can
            // load or generate an overmap. No below-ground landmarks are inferred.
            if( speaker.z() == 0 && !landmark( terrain ) ) {
                std::vector<tripoint_abs_omt> visible;
                for( int dy = -3; dy <= 3; ++dy ) {
                    for( int dx = -3; dx <= 3; ++dx ) {
                        const tripoint_abs_omt target = speaker + point( dx, dy );
                        if( target == speaker || project_to<coords::om>( target.xy() ) != om->first ||
                            !landmark( terrain_at( target ) ) ||
                            !novel( at( "landmark", target ) ) ) {
                            continue;
                        }
                        int sight_points = 3;
                        for( const tripoint_abs_omt &p : line_to( speaker, target ) ) {
                            sight_points -= static_cast<int>( terrain_at( p )->get_see_cost() );
                        }
                        if( sight_points >= 0 ) {
                            visible.push_back( target );
                        }
                    }
                }
                if( !visible.empty() ) {
                    location = random_entry( visible );
                    terrain = terrain_at( location );
                }
            }
            const std::string name = terrain->get_name( om_vision_level::full );
            // Report only the real landmark, not an unobserved interior or loot.
            const std::vector<std::string> places = {
                _( "I'm near %s. Might be worth a look." ),
                _( "Passing %s. Haven't checked inside." ),
                _( "My current landmark is %s." ),
                _( "If you're scouting, I can confirm there's %s here." ),
                _( "I'm in the vicinity of %s. No promises about supplies." ),
                _( "For anyone mapping the area: %s is here." ),
                _( "My position is around %s. Keep your eyes open." ),
                _( "Made it as far as %s. Can't tell what is inside." ),
                _( "Checking the area near %s. Take care if you're coming this way." ),
                _( "There's %s at my position. That's all I've got for now." ),
                _( "I'm calling from around %s. Use your own judgment." ),
                _( "For reference, I'm at %s." )
            };
            const std::vector<std::string> chatter = {
                _( "Anyone else still listening?" ), _( "Keep your batteries dry." ),
                _( "Stay safe out there." ), _( "Don't take unnecessary chances." ),
                _( "Checking in. Hope someone's still on this frequency." ),
                _( "Hard to know who to trust these days." ),
                _( "If you're traveling, keep an eye on your surroundings." ),
                _( "Sometimes the quiet is worse than the noise." ),
                _( "I'm keeping this short to save power." ), _( "Good luck, whoever hears this." ),
                _( "No idea what tomorrow brings." ), _( "Take care of your gear." ),
                _( "Remember to leave yourself a way out." ), _( "Hope you've found somewhere safe." ),
                _( "Still here. That's something." ), _( "Over and out." )
            };
            const auto landmark_key = at( "landmark", location );
            if( one_in( 6 ) || !novel( landmark_key ) ) {
                // A quiet contact can check in, but never repeat a recently
                // sent line or fabricate a discovery to fill an empty slot.
                std::vector<size_t> fresh_lines;
                if( novel( personal_key( "chatter", who.getID().get_value() ), chatter_delay ) ) {
                    for( size_t i = 0; i < chatter.size(); ++i ) {
                        if( novel( "chatter:" + std::to_string( i ), chatter_delay ) ) {
                            fresh_lines.push_back( i );
                        }
                    }
                }
                if( !fresh_lines.empty() ) {
                    // Prefer a line not heard at all in the recent memory window.
                    std::vector<size_t> unused;
                    for( size_t index : fresh_lines ) {
                        if( novel( "chatter:" + std::to_string( index ), recent_lifetime ) ) {
                            unused.push_back( index );
                        }
                    }
                    const size_t index = random_entry( unused.empty() ? fresh_lines : unused );
                    signature = "chatter:" + std::to_string( index );
                    location = speaker;
                    report = chatter[index];
                }
            }
            if( report.empty() ) {
                signature = landmark_key;
                if( !novel( signature ) ) {
                    continue;
                }
                const std::vector<std::string> nearby_places = {
                    _( "There's %s near my route. Might be worth checking." ),
                    _( "For anyone scouting the area, there's %s near here." ),
                    _( "Noticed %s in the vicinity. Haven't checked inside." ),
                    _( "My route passes close to %s. Use your own judgment." )
                };
                const auto kind = immersion_life::classify_site( terrain->get_type_id().str() );
                using immersion_life::site_kind;
                if( kind == site_kind::medical ) {
                    report = string_format( _( "Noticed %s. Might be worth scouting for medical supplies, but I haven't checked inside." ), name );
                } else if( kind == site_kind::industrial || kind == site_kind::transport ) {
                    report = string_format( _( "There is %s around here. Might be of interest to someone looking for tools; no promises." ), name );
                } else if( kind == site_kind::relief ) {
                    report = string_format( _( "Saw %s around here. Don't know whether any supplies remain." ), name );
                } else if( kind == site_kind::research ) {
                    report = string_format( _( "Spotted %s. Haven't checked inside and wouldn't assume it's safe." ), name );
                } else {
                    report = string_format( random_entry( location == speaker ? places : nearby_places ), name );
                }
            }
        }
        if( report.empty() || signature.empty() ) {
            continue;
        }
        if( signature.rfind( "chatter:", 0 ) == 0 ) {
            immersion_survivor_radio::record( survivor_radio_recent,
                                             personal_key( "chatter", who.getID().get_value() ), seconds );
        }
        immersion_survivor_radio::record( survivor_radio_recent, signature, seconds );
        if( regular ) {
            survivor_radio_last_slot = open_slot( elapsed / minutes_per_day,
                                                   elapsed % minutes_per_day );
        }
        survivor_radio_status = "Delivered report from " + who.get_name();
        // Coordinates use the exact same representation as the native overmap footer.
        add_msg( m_info, _( "Radio | %s: %s [%s]" ), who.get_name(), report,
                 display::overmap_position_text( location ) );
        sfx::play_variant_sound( "radio", "static", 100 );
        return; // one message per live poll; at most one regular message per slot
    }
}

bool overmapbuffer::immersion_loaded_terrain( const tripoint_abs_omt &p ) const
{
    return overmaps.count( project_to<coords::om>( p.xy() ) ) != 0;
}

int overmapbuffer::immersion_roaming_count( const tripoint_abs_omt &player, int radius ) const
{
    int count = 0;
    const point_abs_om first = project_to<coords::om>( player.xy() + point( -radius, -radius ) );
    const point_abs_om last = project_to<coords::om>( player.xy() + point( radius, radius ) );
    for( int x = first.x(); x <= last.x(); ++x ) {
        for( int y = first.y(); y <= last.y(); ++y ) {
            const auto found = overmaps.find( point_abs_om( x, y ) );
            if( found == overmaps.end() ) { continue; }
            for( const auto &who : found->second->npcs ) {
                if( who && !who->is_dead_state() && !who->has_trait( trait_id( "NPC_STATIC_NPC" ) ) &&
                    !who->has_trait( trait_id( "NPC_STARTING_NPC" ) ) &&
                    !who->maybe_get_value( "imm_initial_city_resident" ) &&
                    square_dist( who->pos_abs_omt().xy(), player.xy() ) <= radius ) {
                    ++count;
                }
            }
        }
    }
    return count;
}

std::vector<tripoint_abs_omt> overmapbuffer::immersion_initial_population(
    const tripoint_abs_omt &player )
{
    namespace pop = immersion_population;
    const auto settings = pop::effective_settings( get_option<std::string>( "IMM_POPULATION_PRESET" ),
        { get_option<int>( "IMM_CITY_SURVIVORS" ), get_option<int>( "IMM_INITIAL_SHELTER_GROUP" ),
          get_option<int>( "IMM_WANDERER_LIMIT" ) } );
    const int density = settings.city_density;
    if( density == 0 || immersion_seeded_cities.size() >= pop::seeded_city_cap ) {
        return {};
    }
    const auto found = overmaps.find( project_to<coords::om>( player.xy() ) );
    if( found == overmaps.end() ) {
        return {};
    }
    overmap &om = *found->second;
    const city *chosen = nullptr;
    int distance = pop::city_radius + 1;
    for( const city &town : om.cities ) {
        const tripoint_abs_omt center = project_combine( om.pos(), tripoint_om_omt( town.pos, 0 ) );
        const int d = square_dist( player.xy(), center.xy() );
        const auto partial = immersion_city_progress.find( center );
        const bool retry_ready = partial != immersion_city_progress.end() &&
                                 partial->second.retry <= calendar::turn;
        const bool new_city = partial == immersion_city_progress.end() &&
                              immersion_seeded_cities.size() + immersion_city_progress.size() < pop::seeded_city_cap;
        if( d < distance && d <= pop::city_radius && pop::city_target( town.size, density ) > 0 &&
            !immersion_seeded_cities.count( center ) && ( retry_ready || new_city ) ) {
            chosen = &town;
            distance = d;
        }
    }
    if( !chosen ) {
        return {};
    }
    const tripoint_abs_omt center = project_combine( om.pos(), tripoint_om_omt( chosen->pos, 0 ) );
    int existing = 0;
    std::set<tripoint_abs_omt> occupied;
    for( const auto &who : om.npcs ) {
        if( !who || who->is_dead_state() || who->pos_abs_omt().z() != 0 ) {
            continue;
        }
        occupied.insert( who->pos_abs_omt() );
        if( square_dist( center.xy(), who->pos_abs_omt().xy() ) <= chosen->size ) {
            ++existing;
        }
    }
    auto inserted = immersion_city_progress.emplace( center, population_progress{} );
    population_progress &progress = inserted.first->second;
    if( inserted.second ) {
        progress.target = pop::city_target( chosen->size, density );
    }
    // On retry, existing residents may have moved in since the last allocation.
    // Never spawn a duplicate batch just because the prior residents departed.
    progress.credited = pop::reconcile_credit( progress.target, progress.credited, existing );
    const int count = pop::remaining( progress.target, progress.credited, pop::initial_batch );
    if( count == 0 ) {
        immersion_seeded_cities.insert( center );
        immersion_city_progress.erase( center );
        return {};
    }
    // Exclude existing camp footprints, even if no residents are present.
    for( const basecamp &camp : om.camps ) {
        const auto pos = camp.camp_omt_pos();
        for( int x = -1; x <= 1; ++x ) {
            for( int y = -1; y <= 1; ++y ) {
                occupied.insert( pos + point_rel_omt( x, y ) );
            }
        }
    }
    progress.retry = calendar::turn + 6_hours;
    std::vector<tripoint_abs_omt> sites;
    const int radius = std::clamp( chosen->size, 2, 16 );
    for( int x = -radius; x <= radius; ++x ) {
        for( int y = -radius; y <= radius; ++y ) {
            const tripoint_om_omt local( chosen->pos + point( x, y ), 0 );
            if( local.x() < 0 || local.y() < 0 || local.x() >= OMAPX || local.y() >= OMAPY ) {
                continue;
            }
            const tripoint_abs_omt pos = project_combine( om.pos(), local );
            if( square_dist( player.xy(), pos.xy() ) < pop::safe_distance ||
                occupied.count( pos ) || progress.shelters.count( pos ) ||
                !immersion_initial_home_site( om.ter( local ) ) ) {
                continue;
            }
            sites.push_back( pos );
        }
    }
    if( sites.empty() && count > 0 ) {
        return {}; // No safe eligible site yet: retry when the player moves.
    }
    // A fixed spatial ordering makes selection reproducible. Spread over the
    // candidate list rather than filling adjacent houses first.
    std::vector<tripoint_abs_omt> result;
    const int group_size = settings.shelter_group;
    const int n = std::min( pop::shelter_count( count, group_size ), static_cast<int>( sites.size() ) );
    for( int j = 0; j < n; ++j ) {
        const auto &site = sites[static_cast<size_t>( j ) * sites.size() / n];
        progress.shelters.insert( site );
        for( int k = 0; k < group_size && static_cast<int>( result.size() ) < count; ++k ) {
            result.push_back( site );
        }
    }
    progress.credited += static_cast<int>( result.size() );
    if( progress.credited >= progress.target ) {
        immersion_seeded_cities.insert( center );
        immersion_city_progress.erase( center );
    }
    return result;
}

bool overmapbuffer::register_immersion_scavenger( npc &who )
{
    if( !get_option<bool>( "IMM_LIVING_WORLD" ) || !immersion_independent( who ) ||
        who.pos_abs_omt().z() != 0 || immersion_actors.size() >= immersion_actor_cap ) {
        return false;
    }
    const character_id id = who.getID();
    if( immersion_actors.count( id ) != 0 ) {
        return true;
    }
    immersion_scavenger &record = immersion_actors[id];
    record.position = who.pos_abs_omt();
    record.home = record.position;
    if( who.maybe_get_value( "imm_initial_city_resident" ) ) {
        // This is the actual native spawn location, not a simulated visit.
        who.set_value( immersion_autonomy::home_key, who.pos_abs() );
    }
    record.due = calendar::turn + 30_minutes;
    immersion_due.emplace( record.due, id );
    who.mission = NPC_MISSION_TRAVELLING;
    who.goal = npc::no_goal_point;
    who.omt_path.clear();
    return true;
}

bool overmapbuffer::immersion_controls_npc( const npc &who ) const
{
    return get_option<bool>( "IMM_LIVING_WORLD" ) && !who.is_active() &&
           immersion_actors.count( who.getID() ) != 0 && immersion_independent( who, true );
}

bool overmapbuffer::immersion_observer( const npc &who ) const
{
    return who.is_active() && !who.is_fake() && !who.is_hallucination() &&
           ( immersion_independent( who, true ) || immersion_life::shelter_resident( who ) ||
             immersion_life::specialist_resident( who ) );
}

void overmapbuffer::immersion_note_community_change( const tripoint_abs_omt &home )
{
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) ) { return; }
    const auto region = project_to<coords::om>( home.xy() );
    const auto due = immersion_census_due.find( region );
    // Coalesce updates, not a new census for every moved item.
    if( due != immersion_census_due.end() ) {
        due->second = std::min( due->second, calendar::turn + 5_minutes );
    }
}

// Switching simulation authority invalidates regional routes/claims immediately.
// Do not move the actor or load a map from this notification.
void overmapbuffer::immersion_npc_handoff( npc &who, bool entering )
{
    // A reality-bubble handoff cannot retain a live physical supply claim.
    immersion_life::clear_rebuild_supply( who );
    // Local-only community members also invalidate observation freshness;
    // they need not be enrolled in the regional scheduler.
    const auto *membership = who.maybe_get_value( immersion_life::community_key );
    const bool has_membership = membership && membership->is_tripoint();
    if( has_membership ) {
        immersion_note_community_change( project_to<coords::omt>( membership->tripoint() ) );
    }
    who.remove_value( immersion_npc_brain::community_dirty_key );
    if( immersion_life::work_ticket( who, immersion_autonomy::now(),
        immersion_independent( who, true ) && !who.is_enemy() ) == immersion_life::need::none ) {
        immersion_life::clear_work_ticket( who );
    }
    if( entering && has_membership ) {
        // Even a recent board predates this authority transition.
        who.set_value( immersion_life::work_local_pending_key, 1 );
    }
    const auto found = immersion_actors.find( who.getID() );
    if( found == immersion_actors.end() ) { return; }
    immersion_scavenger &r = found->second;
    immersion_due.erase( { r.due, who.getID() } );
    immersion_release_expedition( who.getID() );
    r.position = who.pos_abs_omt();
    if( const diag_value *home = who.maybe_get_value( immersion_autonomy::home_key );
        home && home->is_tripoint() ) {
        r.home = project_to<coords::omt>( home->tripoint() );
    }
    // Remove only a destination owned by the departing regional route;
    // preserve player/native destinations that have replaced it.
    if( entering && immersion_independent( who, true ) && !r.route.empty() &&
        who.goal == r.route.front() ) {
        who.goal = npc::no_goal_point;
        who.omt_path.clear();
    }
    r.route.clear();
    r.phase = 0;
    who.remove_value( "imm_offscreen_storage_wait" );
    r.due = calendar::turn + ( entering ? 30_minutes : 1_minutes );
    immersion_due.emplace( r.due, who.getID() );
    immersion_note_community_change( r.home );
}

std::vector<tripoint_abs_ms> overmapbuffer::immersion_storage_sites( const npc &who ) const
{
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() || who.is_enemy() ) { return {}; }
    const auto site = immersion_settlements.find( project_to<coords::omt>( member->tripoint() ) );
    if( site == immersion_settlements.end() || site->second.kind != 1 ||
        site->second.evacuate_until > calendar::turn ) { return {}; }
    return { site->second.storage_sites.begin(), site->second.storage_sites.end() };
}

bool overmapbuffer::immersion_storage_allowed( const npc &who, const tripoint_abs_ms &tile ) const
{
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() ) { return true; }
    const auto site = immersion_settlements.find( project_to<coords::omt>( member->tripoint() ) );
    return site == immersion_settlements.end() || !site->second.storage_avoid.count( tile );
}

bool overmapbuffer::immersion_register_storage( const npc &who, const tripoint_abs_ms &tile )
{
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() || !who.is_active() || who.is_enemy() ||
        !get_map().inbounds( tile ) ) { return false; }
    const auto home = project_to<coords::omt>( member->tripoint() );
    auto site = immersion_settlements.find( home );
    if( project_to<coords::omt>( tile ) != home || site == immersion_settlements.end() ||
        site->second.kind != 1 || site->second.evacuate_until > calendar::turn ) { return false; }
    auto &zones = site->second.storage_sites;
    if( !immersion_storage_allowed( who, tile ) ) { return false; }
    if( zones.count( tile ) ) { return true; }
    if( zones.size() >= 12 ) { return false; }
    // Physical goods must already exist and have the correct shared tag.
    const tripoint_bub_ms local = get_map().get_bub( tile );
    const std::string tag = immersion_living_world::community_stockpile( home.x(), home.y(), home.z() );
    for( const item &it : get_map().i_at( local ) ) {
        if( it.get_var( immersion_living_world::stockpile_key ) == tag &&
            !it.get_owner().is_null() && it.get_old_owner().is_null() ) {
            const auto suggested = immersion_storage_kind( who, tile );
            auto stack = get_map().i_at( local );
            zones.insert( tile );
            if( suggested != immersion_community::storage_kind::general &&
                std::all_of( stack.begin(), stack.end(),
                    [&]( const item &stored ) {
                        return stored.get_var( immersion_living_world::stockpile_key ) == tag &&
                               immersion_life::storage_accepts( suggested, stored );
                    } ) ) {
                site->second.storage_kinds[tile] = suggested;
            }
            immersion_note_community_change( home );
            return true;
        }
    }
    return false;
}

// Player suggestion for an EMPTY, observed storage location. Never retag
// somebody else's items or silently delete a stockpile. The actor's native
// ownership, trust and physical access still decide whether it can be used.
immersion_community::storage_kind overmapbuffer::immersion_storage_kind( const npc &who,
        const tripoint_abs_ms &tile ) const
{
    using immersion_community::storage_kind;
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() || who.is_enemy() ) { return storage_kind::general; }
    const auto s = immersion_settlements.find( project_to<coords::omt>( member->tripoint() ) );
    if( s == immersion_settlements.end() ) { return storage_kind::general; }
    if( s->second.storage_sites.count( tile ) ) {
        const auto kind = s->second.storage_kinds.find( tile );
        return kind == s->second.storage_kinds.end() ? storage_kind::general : kind->second;
    }
    // An unregistered physical bookcase/cabinet/workshop container may suggest
    // a category; nothing is registered or moved by this lookup.
    map &here = get_map();
    if( !who.is_active() || !here.inbounds( tile ) ||
        project_to<coords::omt>( tile ) != project_to<coords::omt>( member->tripoint() ) ) {
        return storage_kind::general;
    }
    const auto p = here.get_bub( tile );
    if( p.z() != who.posz() || !who.sees( here, p ) || !here.has_furn( p ) ||
        here.is_outside( p ) || !here.can_put_items( p ) ) { return storage_kind::general; }
    const auto kind = immersion_community::classify( here.furn( p ).id().str(),
        static_cast<bool>( here.furn( p ).obj().workbench ),
        here.has_flag_furn( ter_furn_flag::TFLAG_CAN_SIT, p ) );
    return immersion_community::fixture_storage( kind,
        here.has_flag_furn( ter_furn_flag::TFLAG_CONTAINER, p ) );
}

bool overmapbuffer::immersion_toggle_storage_site( const npc &who, const tripoint_abs_ms &absolute,
        immersion_community::storage_kind kind, bool remove )
{
    if( !immersion_life::may_suggest_work( who ) || !get_map().inbounds( absolute ) ) { return false; }
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() ) { return false; }
    const auto home = project_to<coords::omt>( member->tripoint() );
    auto site = immersion_settlements.find( home );
    if( project_to<coords::omt>( absolute ) != home || site == immersion_settlements.end() ||
        site->second.kind != 1 || site->second.evacuate_until > calendar::turn ) { return false; }
    map &here = get_map();
    const tripoint_bub_ms tile = here.get_bub( absolute );
    if( tile.z() != who.posz() || rl_dist( tile, who.pos_bub() ) > SEEX * 2 ||
        !who.sees( here, tile ) || !get_player_character().sees( here, tile ) ||
        !here.i_at( tile ).empty() || here.veh_at( tile ) ||
        here.has_flag( ter_furn_flag::TFLAG_SEALED, tile ) ||
        here.has_flag( ter_furn_flag::TFLAG_DESTROY_ITEM, tile ) ||
        here.has_flag( ter_furn_flag::TFLAG_SWIMMABLE, tile ) ||
        !here.has_floor( tile ) || !here.can_put_items( tile ) || here.is_outside( tile ) ||
        here.dangerous_field_at( tile ) || here.can_see_trap_at( tile, who ) ||
        g->check_zone( zone_type_id( "NO_NPC_PICKUP" ), tile ) ) { return false; }
    auto &zones = site->second.storage_sites;
    if( remove ) {
        if( !zones.count( absolute ) || site->second.storage_avoid.size() >= 12 ) { return false; }
        zones.erase( absolute );
        site->second.storage_kinds.erase( absolute );
        site->second.storage_avoid.insert( absolute );
    } else {
        if( !immersion_community::valid_storage_kind( static_cast<int>( kind ) ) ||
            ( !zones.count( absolute ) && zones.size() >= 12 ) ) { return false; }
        site->second.storage_avoid.erase( absolute );
        zones.insert( absolute );
        if( kind == immersion_community::storage_kind::general ) {
            site->second.storage_kinds.erase( absolute );
        } else {
            site->second.storage_kinds[absolute] = kind;
        }
    }
    immersion_note_community_change( home );
    return true;
}

std::vector<std::pair<tripoint_abs_ms, overmapbuffer::remembered_fixture>>
overmapbuffer::immersion_facility_memory( const npc &who ) const
{
    const auto *member = who.maybe_get_value( immersion_life::community_key );
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) || !member ||
        !member->is_tripoint() || who.is_enemy() ) { return {}; }
    const auto site = immersion_settlements.find( project_to<coords::omt>( member->tripoint() ) );
    if( site == immersion_settlements.end() || site->second.kind != 1 ||
        site->second.evacuate_until > calendar::turn ) { return {}; }
    return { site->second.fixtures.begin(), site->second.fixtures.end() };
}

std::vector<std::pair<tripoint_abs_ms, overmapbuffer::remembered_fixture>>
overmapbuffer::immersion_rebuild_candidates( const npc &who ) const
{
    std::vector<std::pair<tripoint_abs_ms, remembered_fixture>> out;
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) || !member || !member->is_tripoint() ||
        who.is_enemy() || !who.is_active() ) { return out; }
    const auto home = project_to<coords::omt>( member->tripoint() );
    const auto site = immersion_settlements.find( home );
    if( site == immersion_settlements.end() || site->second.kind != 1 ||
        site->second.evacuate_until > calendar::turn || who.pos_abs_omt() != home ) { return out; }
    for( const auto &entry : site->second.fixtures ) {
        if( immersion_community::rebuildable_furniture( entry.second.furniture ) &&
            entry.second.missing && get_map().inbounds( entry.first ) &&
            immersion_community::memory_state( immersion_autonomy::now(),
                to_turn<int>( entry.second.observed ), true ) ==
                immersion_community::facility_state::missing ) { out.push_back( entry ); }
    }
    return out;
}

bool overmapbuffer::immersion_rebuild_started( const npc &who, const tripoint_abs_ms &tile,
        const std::string &project )
{
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() || project.empty() || project.size() > 128 ||
        !who.is_active() || who.is_enemy() ) { return false; }
    const auto site = immersion_settlements.find( project_to<coords::omt>( member->tripoint() ) );
    if( site == immersion_settlements.end() || site->second.kind != 1 ||
        site->second.evacuate_until > calendar::turn ) { return false; }
    auto f = site->second.fixtures.find( tile );
    if( f == site->second.fixtures.end() || !f->second.missing ||
        !immersion_community::rebuildable_furniture( f->second.furniture ) ||
        !get_map().inbounds( tile ) ||
        immersion_community::memory_state( immersion_autonomy::now(),
            to_turn<int>( f->second.observed ), true ) !=
            immersion_community::facility_state::missing ) { return false; }
    f->second.project = project;
    return true;
}

bool overmapbuffer::immersion_rebuild_finished( npc &who, const tripoint_abs_ms &tile )
{
    const diag_value *member = who.maybe_get_value( immersion_life::community_key );
    if( !member || !member->is_tripoint() || !get_map().inbounds( tile ) ) { return false; }
    const auto home = project_to<coords::omt>( member->tripoint() );
    auto site = immersion_settlements.find( home );
    if( site == immersion_settlements.end() || site->second.kind != 1 ) { return false; }
    auto f = site->second.fixtures.find( tile );
    if( f == site->second.fixtures.end() || f->second.project.empty() ||
        get_map().furn( get_map().get_bub( tile ) ).id().str() != f->second.furniture ) { return false; }
    f->second.missing = false;
    f->second.project.clear();
    f->second.observed = calendar::turn;
    immersion_note_community_change( home );
    return true;
}


bool overmapbuffer::immersion_note_facility_use( const npc &who, const tripoint_abs_ms &tile,
        immersion_community::facility kind )
{
    const auto *membership = who.maybe_get_value( immersion_life::community_key );
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) || !membership || !membership->is_tripoint() ||
        !who.is_active() || who.is_enemy() || who.is_dead_state() || !get_map().inbounds( tile ) ||
        rl_dist( who.pos_abs(), tile ) > 1 || tile.z() != who.posz() ) { return false; }
    const auto home = project_to<coords::omt>( membership->tripoint() );
    if( project_to<coords::omt>( tile ) != home ) { return false; }
    const auto site = immersion_settlements.find( home );
    if( site == immersion_settlements.end() || site->second.kind != 1 ) { return false; }
    auto entry = site->second.fixtures.find( tile );
    if( entry == site->second.fixtures.end() || entry->second.missing || entry->second.kind != kind ||
        get_map().furn( get_map().get_bub( tile ) ).id().str() != entry->second.furniture ) { return false; }
    entry->second.completed_uses = immersion_community::completed_facility_use( entry->second.completed_uses );
    entry->second.last_used = calendar::turn;
    return true;
}

const overmapbuffer::community_view *overmapbuffer::immersion_community_view(
    const npc &who ) const
{
    const diag_value *membership = who.maybe_get_value( immersion_life::community_key );
    if( !membership || !membership->is_tripoint() || who.is_enemy() ) {
        return nullptr;
    }
    const auto site = immersion_settlements.find( project_to<coords::omt>( membership->tripoint() ) );
    if( site == immersion_settlements.end() || site->second.kind != 1 ||
        site->second.evacuate_until > calendar::turn ||
        !site->second.community || site->second.community->observed > calendar::turn ||
        calendar::turn - site->second.community->observed > 6_hours ) {
        return nullptr;
    }
    return &*site->second.community;
}

immersion_life::need overmapbuffer::immersion_community_need( const npc &who ) const
{
    using immersion_life::need;
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) || who.is_enemy() ||
        !immersion_independent( who, true ) ) {
        return need::none;
    }
    const diag_value *membership = who.maybe_get_value( immersion_life::community_key );
    if( !membership || !membership->is_tripoint() ) { return need::none; }
    const auto site = immersion_settlements.find( project_to<coords::omt>( membership->tripoint() ) );
    if( site == immersion_settlements.end() || site->second.kind != 1 ||
        site->second.evacuate_until > calendar::turn || site->second.siege_near_until > calendar::turn ) {
        return need::none;
    }
    const auto ticket = immersion_life::work_ticket( who, immersion_autonomy::now(), true );
    if( ticket == need::none || ( !who.is_active() &&
        immersion_community::regional_finished( immersion_life::work_progress( who ).stage ) ) ) {
        return need::none;
    }
    bool matching = false;
    if( who.is_active() ) {
        if( const auto view = immersion_community_view( who ) ) {
            matching = std::any_of( view->jobs.begin(), view->jobs.end(),
                [&]( const immersion_community::member &job ) {
                    return job.id == who.getID().get_value() && job.job == ticket;
                } );
        }
    }
    const auto authority = immersion_community::authority( true, who.is_active(),
        immersion_controls_npc( who ), matching,
        who.maybe_get_value( immersion_life::work_local_pending_key ) != nullptr );
    if( authority == immersion_community::work_authority::local ||
        authority == immersion_community::work_authority::regional ) { return ticket; }
    return need::none;
}

bool overmapbuffer::immersion_valid_escape( const tripoint_abs_omt &pos ) const
{
    const auto om = overmaps.find( project_to<coords::om>( pos.xy() ) );
    const auto site = immersion_settlements.find( pos );
    if( pos.z() != 0 || om == overmaps.end() || om->second->find_camp( pos.xy() ) ||
        ( site != immersion_settlements.end() && ( site->second.kind != 1 ||
          site->second.evacuate_until > calendar::turn ||
          site->second.siege_near_until > calendar::turn ) ) ) { return false; }
    const auto local = project_remain<coords::om>( pos.xy() ).remainder;
    return immersion_walkable( om->second->ter( { local, 0 } ) );
}

std::optional<tripoint_abs_omt> overmapbuffer::immersion_choose_escape(
    const tripoint_abs_omt &origin, const tripoint_abs_omt &threat,
    const tripoint_abs_omt &player ) const
{
    const auto region = project_to<coords::om>( origin.xy() );
    if( origin.z() != 0 || !overmaps.count( region ) ) { return std::nullopt; }
    std::set<tripoint_abs_omt> visited{ origin };
    std::deque<tripoint_abs_omt> frontier{ origin };
    std::optional<tripoint_abs_omt> best;
    int best_score = -1;
    const int starting_distance = rl_dist( origin.xy(), threat.xy() );
    const bool active_area = immersion_near_player( origin, player );
    // Search the already-loaded overmap only. Cardinal steps, radius six,
    // same region, no unknowable interiors or extra map generation.
    while( !frontier.empty() ) {
        const auto current = frontier.front();
        frontier.pop_front();
        if( current != origin ) {
            const int score = immersion_community::evacuation_score(
                rl_dist( origin.xy(), current.xy() ), rl_dist( threat.xy(), current.xy() ),
                starting_distance, immersion_safe_shelter( current ) );
            if( score > best_score ) { best = current; best_score = score; }
        }
        for( const auto &delta : { point_rel_omt( 1, 0 ), point_rel_omt( 0, 1 ),
                                  point_rel_omt( -1, 0 ), point_rel_omt( 0, -1 ) } ) {
            const auto next = current + delta;
            if( visited.size() >= 169 || visited.count( next ) ||
                project_to<coords::om>( next.xy() ) != region ||
                rl_dist( origin.xy(), next.xy() ) > 6 ||
                rl_dist( threat.xy(), next.xy() ) < starting_distance ||
                ( !active_area && immersion_near_player( next, player ) ) ||
                !immersion_valid_escape( next ) ) { continue; }
            visited.insert( next );
            frontier.push_back( next );
        }
    }
    return best;
}

bool overmapbuffer::immersion_shelter_alert( const tripoint_abs_omt &home ) const
{
    const auto site = immersion_settlements.find( home );
    return immersion_siege_enabled() && site != immersion_settlements.end() &&
           site->second.kind == 1 && site->second.siege_near_until > calendar::turn;
}

bool overmapbuffer::immersion_evacuation_pending( const npc &who ) const
{
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) ) { return false; }
    if( const auto *pending = who.maybe_get_value( "imm_evac_destination" );
        pending && pending->is_tripoint() ) { return true; }
    auto home = who.pos_abs_omt();
    const auto *saved = who.maybe_get_value( immersion_autonomy::home_key );
    if( !saved ) { saved = who.maybe_get_value( immersion_life::community_key ); }
    if( saved && saved->is_tripoint() ) { home = project_to<coords::omt>( saved->tripoint() ); }
    const auto site = immersion_settlements.find( home );
    return site != immersion_settlements.end() && site->second.kind == 1 &&
           site->second.evacuate_until > calendar::turn;
}

std::optional<tripoint_abs_omt> overmapbuffer::immersion_evacuation( const npc &who ) const
{
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) ) {
        return std::nullopt;
    }
    if( const diag_value *pending = who.maybe_get_value( "imm_evac_destination" ) ) {
        if( pending->is_tripoint() ) {
            const auto target = project_to<coords::omt>( pending->tripoint() );
            if( immersion_valid_escape( target ) ) { return target; }
            // Never send a survivor into a newly threatened/invalid destination.
            return immersion_choose_escape( who.pos_abs_omt(), target,
                                            get_avatar().pos_abs_omt() );
        }
    }
    auto home = who.pos_abs_omt();
    const auto *saved = who.maybe_get_value( immersion_autonomy::home_key );
    if( !saved ) { saved = who.maybe_get_value( immersion_life::community_key ); }
    if( saved && saved->is_tripoint() ) { home = project_to<coords::omt>( saved->tripoint() ); }
    const auto site = immersion_settlements.find( home );
    if( site != immersion_settlements.end() && site->second.kind == 1 &&
        site->second.evacuate_until > calendar::turn ) {
        const auto target = site->second.evacuation_target;
        if( target != home && immersion_valid_escape( target ) ) { return target; }
        return immersion_choose_escape( who.pos_abs_omt(), home, get_avatar().pos_abs_omt() );
    }
    return std::nullopt;
}

std::optional<tripoint_abs_omt> overmapbuffer::immersion_local_relocation(
    const npc &who, immersion_life::need shortage ) const
{
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) || !who.is_active() ||
        ( shortage != immersion_life::need::food && shortage != immersion_life::need::water ) ) {
        return std::nullopt;
    }
    // A plausible nearby landmark is a destination, not an inventory promise.
    // Only already loaded overmap terrain and reality-bubble tiles are queried.
    const auto origin = who.pos_abs_omt();
    std::optional<tripoint_abs_omt> best;
    int best_dist = 4;
    for( int x = -3; x <= 3; ++x ) {
        for( int y = -3; y <= 3; ++y ) {
            const auto candidate = origin + point_rel_omt( x, y );
            const int distance = square_dist( origin.xy(), candidate.xy() );
            if( distance == 0 || distance >= best_dist || !get_map().inbounds( candidate ) ||
                !immersion_safe_shelter( candidate ) ) { continue; }
            const auto om = overmaps.find( project_to<coords::om>( candidate.xy() ) );
            if( om == overmaps.end() ) { continue; }
            const auto local = project_remain<coords::om>( candidate.xy() ).remainder;
            if( !immersion_life::preferred_site( shortage,
                    om->second->ter( { local, 0 } )->get_type_id().str() ) ) { continue; }
            best = candidate;
            best_dist = distance;
        }
    }
    return best;
}

bool overmapbuffer::immersion_near_siege( const tripoint_abs_omt &pos ) const
{
    if( !immersion_siege_enabled() ) { return false; }
    for( int x = -2; x <= 2; ++x ) {
        for( int y = -2; y <= 2; ++y ) {
            const auto site = immersion_settlements.find( pos + point_rel_omt( x, y ) );
            if( site != immersion_settlements.end() && site->second.siege_near_until > calendar::turn ) {
                return true;
            }
        }
    }
    return false;
}

bool overmapbuffer::immersion_safe_shelter( const tripoint_abs_omt &pos ) const
{
    const auto om = overmaps.find( project_to<coords::om>( pos.xy() ) );
    const auto state = immersion_settlements.find( pos );
    if( om == overmaps.end() || pos.z() != 0 || om->second->find_camp( pos.xy() ) ||
        ( state != immersion_settlements.end() && ( state->second.evacuate_until > calendar::turn ||
          state->second.siege_near_until > calendar::turn ) ) ) {
        return false;
    }
    const point_om_omt local = project_remain<coords::om>( pos.xy() ).remainder;
    return immersion_ordinary_site( om->second->ter( { local, 0 } ) );
}

bool overmapbuffer::immersion_local_routines_allowed( const npc &who ) const
{
    const auto record = immersion_actors.find( who.getID() );
    const bool autonomy = get_option<bool>( "IMM_NPC_AUTONOMY" );
    bool specialist = false;
    if( autonomy && immersion_life::specialist_resident( who ) ) {
        const auto current = who.pos_abs_omt();
        const auto om = overmaps.find( project_to<coords::om>( current.xy() ) );
        if( current.z() == 0 && om != overmaps.end() ) {
            const point_om_omt local = project_remain<coords::om>( current.xy() ).remainder;
            specialist = immersion_life::specialist_home( om->second->ter( { local, 0 } )->get_type_id().str() );
        }
    }
    if( !who.is_active() ||
        !immersion_autonomy::local_eligible( ( immersion_independent( who, autonomy ) ||
              ( autonomy && immersion_life::shelter_resident( who ) ) || specialist ),
            who.get_known_to_u(), autonomy, record != immersion_actors.end(),
            get_option<bool>( "IMM_LIVING_WORLD" ) ) ) {
        return false;
    }
    if( who.is_enemy() && ( !who.immersion_safe() || who.sees( get_map(), get_player_character() ) ) ) {
        return false;
    }
    const auto meeting = survivor_radio_meetings.find( who.getID() );
    if( get_option<bool>( "IMM_SURVIVOR_NETWORK" ) && meeting != survivor_radio_meetings.end() &&
        meeting->second.until > calendar::turn && meeting->second.position == who.pos_abs_omt() ) {
        return false;
    }
    // A local-only survivor need not have an offscreen scheduler record.
    tripoint_abs_omt home = who.pos_abs_omt();
    if( const diag_value *saved = who.maybe_get_value( immersion_autonomy::home_key );
        saved && saved->is_tripoint() ) {
        home = project_to<coords::omt>( saved->tripoint() );
    } else if( record != immersion_actors.end() ) {
        home = record->second.home;
    }
    const auto threat = immersion_settlements.find( home );
    return !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) || threat == immersion_settlements.end() ||
           threat->second.evacuate_until <= calendar::turn;
}

std::optional<tripoint_abs_omt> overmapbuffer::immersion_local_home( npc &who )
{
    if( !immersion_local_routines_allowed( who ) ) {
        return std::nullopt;
    }
    const auto record = immersion_actors.find( who.getID() );
    map &here = get_map();
    const bool shelter = immersion_life::shelter_resident( who );
    const diag_value *saved = who.maybe_get_value( immersion_autonomy::home_key );
    const auto valid_home = [&]( const tripoint_abs_omt &p ) {
        const auto om = overmaps.find( project_to<coords::om>( p.xy() ) );
        if( p.z() != who.posz() || !here.inbounds( p ) || om == overmaps.end() ) {
            return false;
        }
        // Match the native camp exclusion radius without scanning every loaded overmap.
        for( int dx = -3; dx <= 3; ++dx ) {
            for( int dy = -3; dy <= 3; ++dy ) {
                const point_abs_omt nearby = p.xy() + point_rel_omt( dx, dy );
                const auto region = overmaps.find( project_to<coords::om>( nearby ) );
                if( region != overmaps.end() && region->second->find_camp( nearby ) ) {
                    return false;
                }
            }
        }
        const point_om_omt local = project_remain<coords::om>( p.xy() ).remainder;
        return immersion_ordinary_site( om->second->ter( { local, p.z() } ) ) ||
               ( immersion_life::specialist_resident( who ) &&
                 immersion_life::specialist_home( om->second->ter( { local, p.z() } )->get_type_id().str() ) ) ||
               ( shelter && ( ( p == who.pos_abs_omt() && !here.is_outside( who.pos_bub() ) ) ||
                 ( saved && saved->is_tripoint() &&
                   project_to<coords::omt>( saved->tripoint() ) == p ) ) );
    };
    // Save locally without enrolling a known survivor in the offscreen scheduler.
    // A previous stockpile remains authoritative, even if its home is unloaded.
    const diag_value *stock = who.maybe_get_value( immersion_living_world::stockpile_key );
    tripoint_abs_omt home = record != immersion_actors.end() ? record->second.home : who.pos_abs_omt();
    const bool established = ( stock && stock->is_tripoint() ) || ( saved && saved->is_tripoint() );
    if( stock && stock->is_tripoint() ) {
        home = project_to<coords::omt>( stock->tripoint() );
    } else if( saved && saved->is_tripoint() ) {
        home = project_to<coords::omt>( saved->tripoint() );
    } else if( !valid_home( home ) && immersion_sites.count( home ) == 0 &&
               valid_home( who.pos_abs_omt() ) && !here.is_outside( who.pos_bub() ) ) {
        home = who.pos_abs_omt();
    }
    if( !valid_home( home ) ) {
        return std::nullopt;
    }
    if( record != immersion_actors.end() && !established ) {
        record->second.home = home;
    }
    if( get_option<bool>( "IMM_NPC_AUTONOMY" ) && home == who.pos_abs_omt() &&
        !here.is_outside( who.pos_bub() ) && !established ) {
        who.set_value( immersion_autonomy::home_key, who.pos_abs() );
    }
    return home;
}

shared_ptr_fast<npc> overmapbuffer::immersion_find_actor( character_id id,
        const tripoint_abs_omt &pos )
{
    const auto it = overmaps.find( project_to<coords::om>( pos.xy() ) );
    if( it == overmaps.end() ) {
        return nullptr;
    }
    return it->second->find_npc( id );
}

void overmapbuffer::immersion_count( const tripoint_abs_omt &site, bool loot )
{
    const point_abs_om region = project_to<coords::om>( site.xy() );
    if( immersion_regions.size() >= immersion_region_cap && immersion_regions.count( region ) == 0 ) {
        return;
    }
    immersion_region &record = immersion_regions[region];
    int &counter = loot ? record.items : record.trips;
    if( counter < std::numeric_limits<int>::max() ) {
        ++counter;
    }
}

bool overmapbuffer::immersion_expedition_available( const tripoint_abs_omt &site,
        character_id id, time_point now ) const
{
    const auto found = immersion_expeditions.find( site );
    return found == immersion_expeditions.end() || found->second.owner == id ||
           found->second.until <= now || found->second.until > now + 12_hours ||
           !immersion_actors.count( found->second.owner );
}

void overmapbuffer::immersion_release_expedition( character_id id )
{
    const auto owned = immersion_expedition_owner.find( id );
    if( owned == immersion_expedition_owner.end() ) { return; }
    const auto claim = immersion_expeditions.find( owned->second );
    if( claim != immersion_expeditions.end() && claim->second.owner == id ) {
        immersion_expeditions.erase( claim );
    }
    immersion_expedition_owner.erase( owned );
}

bool overmapbuffer::immersion_claim_expedition( character_id id,
        const tripoint_abs_omt &site, time_point now )
{
    if( !id.is_valid() || !immersion_actors.count( id ) || site.z() != 0 ||
        immersion_sites.count( site ) ||
        !immersion_expedition_available( site, id, now ) ) {
        return false;
    }
    const auto old = immersion_expeditions.find( site );
    if( old != immersion_expeditions.end() && old->second.owner != id ) {
        immersion_release_expedition( old->second.owner );
    }
    immersion_release_expedition( id );
    if( immersion_expeditions.size() >= immersion_actor_cap ) {
        return false;
    }
    immersion_expeditions.emplace( site, immersion_expedition{ id, now + 12_hours } );
    immersion_expedition_owner.emplace( id, site );
    return true;
}

std::vector<tripoint_abs_omt> overmapbuffer::immersion_find_route(
    const tripoint_abs_omt &from, const tripoint_abs_omt &player,
    const std::optional<tripoint_abs_omt> &destination, immersion_life::need wanted, const npc *observer )
{
    // BFS is limited to one already-loaded overmap and at most 169 cells.
    // It neither generates terrain nor pathfinds through the reality bubble.
    const point_abs_om region = project_to<coords::om>( from.xy() );
    const auto om_it = overmaps.find( region );
    if( om_it == overmaps.end() || from.z() != 0 ) {
        return {};
    }
    overmap &om = *om_it->second;
    std::map<tripoint_abs_omt, tripoint_abs_omt> parent;
    std::deque<tripoint_abs_omt> frontier;
    parent.emplace( from, from );
    frontier.push_back( from );
    std::optional<tripoint_abs_omt> found;
    std::optional<tripoint_abs_omt> fallback;
    std::optional<tripoint_abs_omt> ordinary;
    auto knowledge = observer ? immersion_life::knowledge( *observer ) : std::vector<immersion_life::event>{};
    if( observer ) {
        const auto own = immersion_life::observations( *observer );
        knowledge.insert( knowledge.end(), own.begin(), own.end() );
    }
    const auto known_at = [&]( const tripoint_abs_omt &pos, immersion_life::event_kind kind ) {
        return std::any_of( knowledge.begin(), knowledge.end(), [&]( const immersion_life::event &e ) {
            return e.kind == kind && e.x == pos.x() && e.y == pos.y() && e.z == pos.z() &&
                   immersion_life::fresh( e, to_turn<int>( calendar::turn ) );
        } );
    };
    while( !frontier.empty() && parent.size() <= 169 ) {
        const tripoint_abs_omt current = frontier.front();
        frontier.pop_front();
        const point_om_omt local = project_remain<coords::om>( current.xy() ).remainder;
        const oter_id terrain = om.ter( { local, 0 } );
        if( current != from ) {
            if( destination && current == *destination ) {
                found = current;
                break;
            }
            if( !destination && immersion_ordinary_site( terrain ) &&
                immersion_sites.count( current ) == 0 && !om.find_camp( current.xy() ) &&
                ( !observer || immersion_expedition_available( current, observer->getID(),
                    calendar::turn ) ) ) {
                if( !ordinary && !known_at( current, immersion_life::event_kind::scavenged ) ) {
                    ordinary = current;
                }
                if( wanted == immersion_life::need::none ||
                    immersion_life::preferred_site( wanted, terrain->get_type_id().str() ) ||
                    ( wanted == immersion_life::need::water && known_at( current, immersion_life::event_kind::water_source ) ) ) {
                    found = current;
                    break;
                }
            }
            if( !destination && !fallback && rl_dist( current, from ) >= 3 &&
                !immersion_ordinary_site( terrain ) ) {
                fallback = current;
            }
        }
        for( const point_rel_omt &delta : { point_rel_omt( 1, 0 ), point_rel_omt( 0, 1 ),
                                            point_rel_omt( -1, 0 ), point_rel_omt( 0, -1 ) } ) {
            const tripoint_abs_omt next = current + delta;
            if( parent.count( next ) || rl_dist( from.xy(), next.xy() ) > 6 ||
                project_to<coords::om>( next.xy() ) != region ||
                immersion_near_player( next, player ) ||
                ( !destination && ( known_at( next, immersion_life::event_kind::danger ) ||
                  known_at( next, immersion_life::event_kind::artifact_seen ) ||
                  known_at( next, immersion_life::event_kind::siege_near ) ) ) ) {
                continue;
            }
            const point_om_omt next_local = project_remain<coords::om>( next.xy() ).remainder;
            if( !immersion_walkable( om.ter( { next_local, 0 } ) ) ) {
                continue;
            }
            parent.emplace( next, current );
            frontier.push_back( next );
        }
    }
    if( !found ) {
        found = ordinary ? ordinary : fallback;
    }
    // Reverse route: back() is always the next physically adjacent OMT.
    std::vector<tripoint_abs_omt> route;
    if( found ) {
        for( tripoint_abs_omt cursor = *found; cursor != from; cursor = parent.at( cursor ) ) {
            route.push_back( cursor );
        }
    }
    return route;
}

void overmapbuffer::advance_immersion_world( time_point now, const tripoint_abs_omt &player )
{
    if( !get_option<bool>( "IMM_LIVING_WORLD" ) ) {
        return;
    }
    advance_immersion_regions( now, player );
    // Oldest due first, with a fixed work budget and no repeated processing of
    // the same NPC in a single slice. Overdue work stays in the ordered queue.
    std::vector<character_id> work;
    while( work.size() < 16 && !immersion_due.empty() && immersion_due.begin()->first <= now ) {
        work.push_back( immersion_due.begin()->second );
        immersion_due.erase( immersion_due.begin() );
    }
    for( character_id id : work ) {
        auto it = immersion_actors.find( id );
        if( it == immersion_actors.end() ) {
            continue;
        }
        immersion_scavenger &rec = it->second;
        if( rec.phase != 1 && rec.phase != 2 ) {
            immersion_release_expedition( id );
        }
        const bool region_loaded = overmaps.count( project_to<coords::om>( rec.position.xy() ) ) != 0;
        const shared_ptr_fast<npc> who = immersion_find_actor( id, rec.position );
        if( !who ) {
            if( region_loaded ) {
                // Removed, dead, or moved to another region under vanilla authority.
                immersion_release_expedition( id );
                immersion_actors.erase( it );
                continue;
            }
            rec.due = now + 1_hours;
        } else if( !immersion_independent( *who, true ) ) {
            // Permanently release players' allies, mission participants and protected NPCs.
            immersion_release_expedition( id );
            immersion_actors.erase( it );
            continue;
        } else if( who->is_active() || immersion_near_player( who->pos_abs_omt(), player ) ) {
            immersion_release_expedition( id );
            rec.position = who->pos_abs_omt();
            const diag_value *stock = who->maybe_get_value( immersion_living_world::stockpile_key );
            const diag_value *saved = who->maybe_get_value( immersion_autonomy::home_key );
            if( saved && saved->is_tripoint() ) {
                rec.home = project_to<coords::omt>( saved->tripoint() );
            } else if( immersion_sites.count( rec.home ) == 0 &&
                !( stock && stock->is_tripoint() &&
                   project_to<coords::omt>( stock->tripoint() ) == rec.home ) ) {
                rec.home = rec.position;
            }
            rec.route.clear();
            rec.phase = 0;
            rec.due = now + 30_minutes;
        } else {
            if( rec.position != who->pos_abs_omt() ) {
                immersion_release_expedition( id );
                rec.position = who->pos_abs_omt();
                const diag_value *stock = who->maybe_get_value( immersion_living_world::stockpile_key );
                const diag_value *saved = who->maybe_get_value( immersion_autonomy::home_key );
                if( saved && saved->is_tripoint() ) {
                    rec.home = project_to<coords::omt>( saved->tripoint() );
                } else if( !( stock && stock->is_tripoint() &&
                       project_to<coords::omt>( stock->tripoint() ) == rec.home ) ) {
                    rec.home = rec.position;
                }
                rec.phase = 0;
                rec.route.clear();
            }
            who->mission = NPC_MISSION_TRAVELLING;
            who->omt_path.clear();
            const auto shelter_threat = immersion_settlements.find( rec.home );
            if( const auto *pending = who->maybe_get_value( "imm_evac_destination" );
                pending && pending->is_tripoint() ) {
                const auto target = immersion_evacuation( *who );
                if( !target || ( !rec.route.empty() && rec.route.front() != *target ) ) {
                    immersion_release_expedition( id );
                    rec.route.clear();
                }
                if( !target ) {
                    // A blocked escape is retried at the bounded regional cadence.
                    who->goal = npc::no_goal_point;
                    rec.due = now + 30_minutes;
                    immersion_due.emplace( rec.due, id );
                    continue;
                }
                if( rec.route.empty() ) {
                    if( *target == rec.position ) {
                        if( immersion_safe_shelter( rec.position ) &&
                            !who->maybe_get_value( "imm_evac_departure" ) ) {
                            rec.home = rec.position;
                            who->set_value( immersion_autonomy::home_key, who->pos_abs() );
                            if( immersion_sites.size() < immersion_site_cap ) {
                                immersion_sites.emplace( rec.position, immersion_site{ id, now, true } );
                            }
                            immersion_life::record( *who, immersion_life::event_kind::resettled, rec.position );
                        }
                        who->remove_value( "imm_evac_departure" );
                        who->remove_value( "imm_evac_destination" );
                        who->remove_value( "imm_relocation_requested" );
                        who->remove_value( "imm_evac_started" );
                        rec.phase = 0;
                    } else {
                        auto route = immersion_find_route( rec.position, player, *target );
                        if( !route.empty() && route.front() == *target ) {
                            immersion_release_expedition( id );
                            if( !who->maybe_get_value( "imm_evac_departure" ) ) {
                                rec.home = *target; // already left the former shelter
                            }
                            who->set_value( "imm_evac_destination", project_to<coords::ms>( *target ) );
                            rec.route = std::move( route );
                            rec.phase = 3;
                        }
                        who->goal = rec.route.empty() ? npc::no_goal_point : rec.route.front();
                        rec.due = now + 30_minutes;
                        immersion_due.emplace( rec.due, id );
                        continue;
                    }
                }
            }
            if( immersion_siege_enabled() &&
                shelter_threat != immersion_settlements.end() && shelter_threat->second.kind == 1 &&
                shelter_threat->second.siege_near_until > now ) {
                immersion_life::record( *who, immersion_life::event_kind::siege_near, rec.home );
            }
            if( get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) &&
                shelter_threat != immersion_settlements.end() && shelter_threat->second.kind == 1 &&
                shelter_threat->second.evacuate_until > now &&
                !who->maybe_get_value( "imm_evac_departure" ) ) {
                const auto target = immersion_evacuation( *who );
                auto escape = target ? immersion_find_route( rec.position, player, *target ) :
                              std::vector<tripoint_abs_omt>{};
                if( target && !escape.empty() && escape.front() == *target ) {
                    immersion_release_expedition( id );
                    who->set_value( "imm_evac_departure", project_to<coords::ms>( rec.home ) );
                    who->set_value( "imm_evac_destination",
                                    project_to<coords::ms>( *target ) );
                    who->set_value( "imm_evac_started", to_turn<int>( now ) );
                    survivor_radio_meetings.erase( id );
                    rec.route = std::move( escape );
                    rec.phase = 3;
                    rec.due = now + 30_minutes;
                    who->goal = rec.route.front();
                    immersion_due.emplace( rec.due, id );
                    continue;
                }
            }
            if( !who->maybe_get_value( "imm_evac_departure" ) &&
                !who->maybe_get_value( "imm_evac_destination" ) &&
                survivor_radio_holding( *who, now ) ) {
                who->goal = npc::no_goal_point;
                rec.due = std::min( survivor_radio_meetings.at( id ).until, now + 30_minutes );
                immersion_due.emplace( rec.due, id );
                continue;
            }
            // Reuse the existing bounded route planner and its existing tick
            // budget, only when a loaded-map routine requested a return.
            const diag_value *stock = who->maybe_get_value( immersion_living_world::stockpile_key );
            const bool known_stockpile = stock && stock->is_tripoint() &&
                                         project_to<coords::omt>( stock->tripoint() ) == rec.home;
            if( known_stockpile && who->maybe_get_value( immersion_living_world::return_key ) &&
                rec.position == rec.home ) {
                // Wait briefly for physical storage access, not forever. Keep
                // all carried supplies and resume regional objectives after the
                // bounded wait. No imaginary delivery or inventory mutation.
                const int seconds = to_turn<int>( now );
                const int since = immersion_autonomy::number( *who, "imm_offscreen_storage_wait", -1 );
                if( since < 0 || since > seconds ) {
                    who->set_value( "imm_offscreen_storage_wait", seconds );
                }
                if( since < 0 || since > seconds || seconds - since < 60 * 60 ) {
                    immersion_release_expedition( id );
                    rec.route.clear();
                    rec.phase = 0;
                    rec.due = now + 30_minutes;
                    who->goal = npc::no_goal_point;
                    immersion_due.emplace( rec.due, id );
                    continue;
                }
                who->remove_value( immersion_living_world::return_key );
                who->remove_value( "imm_offscreen_storage_wait" );
            }
            if( known_stockpile && who->maybe_get_value( immersion_living_world::return_key ) &&
                rec.position != rec.home && rec.phase != 3 ) {
                auto route = immersion_find_route( rec.position, player, rec.home );
                if( !route.empty() && route.front() == rec.home ) {
                    immersion_release_expedition( id );
                    rec.route = std::move( route );
                    rec.phase = 3;
                    rec.due = now + 30_minutes;
                    who->goal = rec.home;
                    immersion_due.emplace( rec.due, id );
                    continue;
                }
            }
            if( rec.phase == 0 ) {
                // Independent survivors can converge on a real, already established
                // shelter. No recruitment into player camps or authored settlements.
                const auto shelter = immersion_shelter_near( id, rec.position, player );
                if( shelter && !known_stockpile && !who->maybe_get_value( immersion_autonomy::home_key ) &&
                    *shelter != rec.home && *shelter != rec.position ) {
                    rec.route = immersion_find_route( rec.position, player, *shelter );
                    if( !rec.route.empty() ) {
                        rec.home = *shelter;
                        rec.phase = 3;
                        rec.due += 30_minutes;
                    }
                }
                if( rec.phase == 0 ) {
                    const auto assigned = immersion_community_need( *who );
                    const auto wanted = immersion_life::shortages( *who, assigned );
                    immersion_life::note_shortage( *who, immersion_life::resource_need(
                        immersion_life::carried( *who ), immersion_life::role( *who ),
                        who->get_hunger(), who->get_thirst() ) );
                    rec.route = immersion_find_route( rec.position, player, std::nullopt, wanted, &*who );
                    // Ordinary destinations are claimed before movement, not
                    // on arrival; a failed claim retries rather than competing.
                    if( !rec.route.empty() ) {
                        const auto target = rec.route.front();
                        const auto om = overmaps.find( project_to<coords::om>( target.xy() ) );
                        const auto local = project_remain<coords::om>( target.xy() ).remainder;
                        if( om != overmaps.end() && immersion_ordinary_site( om->second->ter( { local, 0 } ) ) &&
                            !immersion_claim_expedition( id, target, now ) ) {
                            rec.route.clear();
                        }
                    }
                    if( !rec.route.empty() && assigned != immersion_life::need::none && assigned == wanted ) {
                        immersion_life::regional_work( *who, immersion_community::work_stage::regional_planned,
                                                       rec.route.front() );
                    }
                    rec.phase = rec.route.empty() ? 0 : 1;
                    rec.due += rec.route.empty() ? 6_hours : 30_minutes;
                }
            } else if( rec.phase == 2 ) {
                const auto om_it = overmaps.find( project_to<coords::om>( rec.position.xy() ) );
                const point_om_omt local = project_remain<coords::om>( rec.position.xy() ).remainder;
                if( om_it != overmaps.end() &&
                    immersion_ordinary_site( om_it->second->ter( { local, 0 } ) ) &&
                    !om_it->second->find_camp( rec.position.xy() ) &&
                    immersion_claim_expedition( id, rec.position, now ) &&
                    immersion_sites.size() < immersion_site_cap &&
                    immersion_sites.emplace( rec.position, immersion_site{ id, now, false } ).second ) {
                    if( rec.trips < std::numeric_limits<int>::max() ) {
                        ++rec.trips;
                    }
                    immersion_count( rec.position, false );
                    immersion_life::record( *who, immersion_life::event_kind::visited, rec.position );
                    if( get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) ) {
                        const auto wanted = immersion_life::shortages( *who );
                        const int seconds = to_turn<int>( now );
                        const auto danger = immersion_settlements.find( rec.position );
                        const bool safe_site = danger == immersion_settlements.end() ||
                                               danger->second.evacuate_until <= now;
                        const bool relocate = immersion_life::relocation_allowed( wanted,
                            seconds - immersion_autonomy::number( *who,
                                immersion_life::shortage_since_key, seconds ),
                            seconds - immersion_autonomy::number( *who,
                                immersion_life::relocation_key, seconds - 24 * 60 * 60 ),
                            who->maybe_get_value( immersion_living_world::stockpile_key ) != nullptr,
                            immersion_life::preferred_site( wanted,
                                om_it->second->ter( { local, 0 } )->get_type_id().str() ), safe_site );
                        if( relocate || ( immersion_sites.count( rec.home ) == 0 &&
                                          !who->maybe_get_value( immersion_autonomy::home_key ) ) ) {
                            const auto former_home = rec.home;
                            rec.home = rec.position;
                            if( relocate ) {
                                immersion_note_community_change( former_home );
                                who->set_value( immersion_autonomy::home_key, who->pos_abs() );
                                who->set_value( immersion_life::relocation_key, seconds );
                                who->remove_value( immersion_life::return_key );
                                who->remove_value( immersion_life::community_key );
                                immersion_life::clear_work_ticket( *who );
                                who->remove_value( immersion_living_world::stockpile_key );
                                who->remove_value( immersion_living_world::return_key );
                                immersion_life::record( *who, immersion_life::event_kind::resettled, rec.home );
                            }
                        }
                    }
                }
                // A regional visit is evidence of travel, never physical delivery.
                if( immersion_life::regional_work( *who, immersion_community::work_stage::surveyed,
                                                   rec.position ) ) {
                    immersion_life::record( *who, immersion_life::event_kind::expedition_surveyed, rec.position );
                }
                immersion_note_community_change( rec.home );
                immersion_release_expedition( id );
                rec.route = immersion_find_route( rec.position, player, rec.home );
                rec.phase = rec.route.empty() ? 0 : 3;
                rec.due += rec.route.empty() ? 6_hours : 30_minutes;
            } else if( !rec.route.empty() ) {
                const tripoint_abs_omt next = rec.route.back();
                const auto om_it = overmaps.find( project_to<coords::om>( rec.position.xy() ) );
                point_abs_om region;
                point_om_omt local;
                std::tie( region, local ) = project_remain<coords::om>( next.xy() );
                if( om_it == overmaps.end() || next.z() != 0 ||
                    region != project_to<coords::om>( rec.position.xy() ) ||
                    std::abs( next.x() - rec.position.x() ) + std::abs( next.y() - rec.position.y() ) != 1 ||
                    immersion_near_player( next, player ) ||
                    !immersion_walkable( om_it->second->ter( { local, 0 } ) ) ) {
                    immersion_release_expedition( id );
                    if( rec.phase == 1 ) {
                        immersion_life::regional_work( *who, immersion_community::work_stage::blocked,
                                                       rec.route.front() );
                        immersion_note_community_change( rec.home );
                    }
                    rec.route.clear();
                    // Keep a real evacuation/relocation intent when a route
                    // reaches the bubble or becomes invalid. The next owner
                    // revalidates it from the actual NPC position.
                    rec.phase = 0;
                    rec.due = now + 2_hours;
                } else {
                    // Spread inhabitants of the same shelter across distinct squares.
                    const int offset = id.get_value() % 8;
                    who->spawn_at_precise( project_to<coords::ms>( next ) +
                                           point_rel_ms( SEEX - 4 + offset, SEEY - 4 + offset ) );
                    rec.position = who->pos_abs_omt();
                    if( rec.position != next ) {
                        immersion_release_expedition( id );
                        if( rec.phase == 1 ) {
                            immersion_life::regional_work( *who, immersion_community::work_stage::blocked,
                                                           rec.route.front() );
                            immersion_note_community_change( rec.home );
                        }
                        rec.route.clear();
                        rec.phase = 0;
                        // Preserve evacuation intent across failed position changes.
                        rec.due = now + 30_minutes;
                        immersion_due.emplace( rec.due, id );
                        continue;
                    }
                    // Actual steps, not proposed routes, generate departure evidence.
                    if( rec.phase == 1 && immersion_life::regional_work( *who,
                        immersion_community::work_stage::regional_travelling, rec.route.front() ) ) {
                        immersion_life::record( *who, immersion_life::event_kind::expedition_departed, rec.position );
                    }
                    immersion_autonomy::clear_resume( *who );
                    if( const diag_value *departure = who->maybe_get_value( "imm_evac_departure" ) ) {
                        if( departure->is_tripoint() ) {
                            const tripoint_abs_omt former = project_to<coords::omt>( departure->tripoint() );
                            rec.home = rec.route.front();
                            who->remove_value( immersion_autonomy::home_key );
                            who->remove_value( immersion_living_world::stockpile_key );
                            who->remove_value( immersion_living_world::return_key );
                            who->remove_value( immersion_life::return_key );
                            who->remove_value( immersion_life::community_key );
                            immersion_life::clear_work_ticket( *who );
                            immersion_note_community_change( former );
                            who->set_value( "imm_evac_destination", project_to<coords::ms>( rec.home ) );
                            const bool shortage = who->maybe_get_value( "imm_relocation_requested" ) != nullptr;
                            immersion_life::record( *who, shortage ? immersion_life::event_kind::left_shortage :
                                                    immersion_life::event_kind::evacuated, former );
                            if( shortage ) {
                                who->set_value( immersion_life::relocation_key, to_turn<int>( now ) );
                            }
                        }
                        who->remove_value( "imm_evac_departure" );
                    }
                    rec.route.pop_back();
                    if( rec.route.empty() ) {
                        if( rec.phase == 3 && rec.position == rec.home ) {
                            const diag_value *destination = who->maybe_get_value( "imm_evac_destination" );
                            const bool evac_arrival = destination && destination->is_tripoint() &&
                                                      project_to<coords::omt>( destination->tripoint() ) == rec.position;
                            const bool shelter_site = immersion_ordinary_site( om_it->second->ter( { local, 0 } ) ) &&
                                                      !om_it->second->find_camp( rec.position.xy() );
                            const auto known_threat = immersion_settlements.find( rec.position );
                            const bool safe_site = known_threat == immersion_settlements.end() ||
                                                   ( known_threat->second.evacuate_until <= now &&
                                                     known_threat->second.siege_near_until <= now );
                            if( evac_arrival && shelter_site && safe_site ) {
                                who->set_value( immersion_autonomy::home_key, who->pos_abs() );
                                // A real arrival establishes a site, without consuming or
                                // inventing any items; reconciliation is not requested.
                                if( immersion_sites.size() < immersion_site_cap ) {
                                    immersion_sites.emplace( rec.position, immersion_site{ id, now, true } );
                                }
                                immersion_life::record( *who, immersion_life::event_kind::resettled, rec.position );
                            } else {
                                immersion_life::record( *who, shelter_site && safe_site ? immersion_life::event_kind::arrived :
                                                       immersion_life::event_kind::visited, rec.position );
                            }
                            if( evac_arrival ) {
                                who->remove_value( "imm_evac_destination" );
                                who->remove_value( "imm_relocation_requested" );
                                who->remove_value( "imm_evac_started" );
                            }
                        }
                        rec.phase = rec.phase == 1 ? 2 : 0;
                        rec.due += rec.phase == 2 ? 3_hours : 6_hours;
                    } else {
                        rec.due += 30_minutes;
                    }
                }
            } else {
                rec.phase = 0;
                rec.due = now + 6_hours;
            }
            who->goal = rec.route.empty() ? npc::no_goal_point : rec.route.front();
            // A year-long jump must not replay a year of local errands. Keep at
            // most one day of backlog; individual routes still move cardinally.
            if( rec.due < now - 1_days ) {
                rec.due = now - 1_days;
            }
        }
        immersion_due.emplace( rec.due, id );
    }
}

void overmapbuffer::reconcile_immersion_site( map &here, const tripoint_abs_omt &site, bool fresh )
{
    if( !get_option<bool>( "IMM_LIVING_WORLD" ) || immersion_sites.empty() ) {
        return;
    }
    auto claim = immersion_sites.find( site );
    if( claim == immersion_sites.end() || claim->second.closed ) {
        return;
    }
    // Close even if reconciliation fails. No later retry may modify a played map.
    claim->second.closed = true;
    const auto region = overmaps.find( project_to<coords::om>( site.xy() ) );
    if( region == overmaps.end() ) {
        return;
    }
    const point_om_omt local = project_remain<coords::om>( site.xy() ).remainder;
    if( immersion_life::custom_visit( region->second->ter( { local, site.z() } )->get_type_id().str() ) ) {
        return; // custom locations never lose loot to abstract reconciliation
    }
    if( !fresh || calendar::turn > claim->second.claimed + 7_days ) {
        return;
    }
    auto rec = immersion_actors.find( claim->second.actor );
    if( rec == immersion_actors.end() ) {
        return;
    }
    const shared_ptr_fast<npc> actor = immersion_find_actor( rec->first, rec->second.position );
    if( !actor || actor->is_active() || !immersion_independent( *actor, true ) ||
        actor->maybe_get_value( immersion_living_world::return_key ) ||
        immersion_near_player( actor->pos_abs_omt(), get_avatar().pos_abs_omt() ) ) {
        return;
    }
    // Only existing ordinary loose items on the freshly generated ground floor.
    // One item/stack at most; never vehicles, containers, rare gear, quests or owned goods.
    for( int y = 0; y < SEEY * 2; ++y ) {
        for( int x = 0; x < SEEX * 2; ++x ) {
            const tripoint_bub_ms pos( x, y, 0 );
            for( item &it : here.i_at( pos ) ) {
                if( !immersion_common_loot( it ) || !actor->can_pickWeight( it ) ||
                    !actor->can_pickVolume( it, true ) ) {
                    continue;
                }
                item cargo = it;
                cargo.set_owner( *actor );
                // Never drop or auto-wield at an off-screen NPC's position.
                if( actor->i_add( std::move( cargo ), false, nullptr, nullptr, false, false ) ) {
                    here.i_rem( pos, &it );
                    if( rec->second.items < std::numeric_limits<int>::max() ) {
                        ++rec->second.items;
                    }
                    immersion_count( site, true );
                    immersion_life::record( *actor, immersion_life::event_kind::scavenged, site );
                    return;
                }
            }
        }
    }
}

void overmapbuffer::serialize_immersion_world( JsonOut &json ) const
{
    json.start_object();
    json.member( "version", 2 );
    json.member( "seeded_cities" );
    json.start_array();
    for( const auto &pos : immersion_seeded_cities ) {
        json.start_object();
        json.member( "position", pos );
        json.end_object();
    }
    json.end_array();
    json.member( "city_population_progress" );
    json.start_array();
    for( const auto &entry : immersion_city_progress ) {
        json.start_object();
        json.member( "position", entry.first );
        json.member( "target", entry.second.target );
        json.member( "credited", entry.second.credited );
        json.member( "retry", entry.second.retry );
        json.member( "shelters" );
        json.start_array();
        for( const auto &site : entry.second.shelters ) { json.write( site ); }
        json.end_array();
        json.end_object();
    }
    json.end_array();
    json.member( "radio_last", survivor_radio_last );
    json.member( "radio_last_slot", survivor_radio_last_slot );
    json.member( "radio_recent" );
    json.start_array();
    for( const auto &entry : survivor_radio_recent ) {
        json.start_object();
        json.member( "key", entry.first );
        json.member( "when", entry.second );
        json.end_object();
    }
    json.end_array();
    json.member( "radio_rosters" );
    json.start_array();
    for( const auto &entry : survivor_radio_rosters ) {
        json.start_object();
        json.member( "region", entry.first );
        std::vector<int> ids;
        for( character_id id : entry.second ) {
            ids.push_back( id.get_value() );
        }
        json.member( "ids", ids );
        json.end_object();
    }
    json.end_array();
    json.member( "radio_meetings" );
    json.start_array();
    for( const auto &entry : survivor_radio_meetings ) {
        json.start_object();
        json.member( "id", entry.first.get_value() );
        json.member( "position", entry.second.position );
        json.member( "until", entry.second.until );
        json.end_object();
    }
    json.end_array();
    json.member( "actors" );
    json.start_array();
    for( const auto &entry : immersion_actors ) {
        const immersion_scavenger &r = entry.second;
        json.start_object();
        json.member( "id", entry.first.get_value() );
        json.member( "position", r.position );
        json.member( "home", r.home );
        json.member( "route", r.route );
        json.member( "due", r.due );
        json.member( "phase", r.phase );
        json.member( "trips", r.trips );
        json.member( "items", r.items );
        json.end_object();
    }
    json.end_array();
    json.member( "expedition_claims" );
    json.start_array();
    for( const auto &entry : immersion_expeditions ) {
        json.start_object();
        json.member( "position", entry.first );
        json.member( "id", entry.second.owner.get_value() );
        json.member( "until", entry.second.until );
        json.end_object();
    }
    json.end_array();
    json.member( "sites" );
    json.start_array();
    for( const auto &entry : immersion_sites ) {
        json.start_object();
        json.member( "position", entry.first );
        json.member( "actor", entry.second.actor.get_value() );
        json.member( "claimed", entry.second.claimed );
        json.member( "closed", entry.second.closed );
        json.end_object();
    }
    json.end_array();
    json.member( "regions" );
    json.start_array();
    for( const auto &entry : immersion_regions ) {
        json.start_object();
        json.member( "position", entry.first );
        json.member( "trips", entry.second.trips );
        json.member( "items", entry.second.items );
        json.end_object();
    }
    json.end_array();
    json.member( "settlements" );
    json.start_array();
    for( const auto &entry : immersion_settlements ) {
        const immersion_settlement &r = entry.second;
        json.start_object();
        json.member( "position", entry.first );
        json.member( "kind", r.kind );
        json.member( "residents", r.residents );
        json.member( "footprint", r.footprint );
        json.member( "defenses", r.defenses );
        json.member( "activity", r.activity );
        json.member( "pressure", r.pressure );
        json.member( "desired", r.desired );
        json.member( "dispatched", r.dispatched );
        json.member( "sieges", r.sieges );
        json.member( "warned", r.warned );
        json.member( "census", r.census );
        json.member( "next_siege", r.next_siege );
        json.member( "mobilize_until", r.mobilize_until );
        json.member( "evacuate_until", r.evacuate_until );
        json.member( "siege_near_until", r.siege_near_until );
        json.member( "evacuation_target", r.evacuation_target );
        json.member( "storage_sites" );
        json.start_array();
        for( const auto &tile : r.storage_sites ) { json.write( tile ); }
        json.end_array();
        json.member( "storage_avoid" );
        json.start_array();
        for( const auto &tile : r.storage_avoid ) { json.write( tile ); }
        json.end_array();
        json.member( "fixtures" );
        json.start_array();
        for( const auto &entry : r.fixtures ) {
            json.start_object();
            json.member( "tile", entry.first );
            json.member( "furniture", entry.second.furniture );
            json.member( "floor", entry.second.floor );
            json.member( "missing", entry.second.missing );
            json.member( "project", entry.second.project );
            json.member( "kind", static_cast<int>( entry.second.kind ) );
            json.member( "observed", entry.second.observed );
            json.member( "completed_uses", entry.second.completed_uses );
            json.member( "last_used", entry.second.last_used );
            json.end_object();
        }
        json.end_array();
        json.member( "storage_kinds" );
        json.start_array();
        for( const auto &entry : r.storage_kinds ) {
            json.start_object();
            json.member( "tile", entry.first );
            json.member( "kind", static_cast<int>( entry.second ) );
            json.end_object();
        }
        json.end_array();
        json.end_object();
    }
    json.end_array();
    json.end_object();
}

void overmapbuffer::deserialize_immersion_world( const JsonValue &value )
{
    survivor_radio_rosters.clear();
    survivor_radio_recent.clear();
    survivor_radio_meetings.clear();
    survivor_radio_last = calendar::before_time_starts;
    survivor_radio_last_slot = -1;
    survivor_radio_status.clear();
    immersion_actors.clear();
    immersion_due.clear();
    immersion_sites.clear();
    immersion_expeditions.clear();
    immersion_expedition_owner.clear();
    immersion_regions.clear();
    immersion_seeded_cities.clear();
    immersion_city_progress.clear();
    immersion_settlements.clear();
    const JsonObject data = value;
    data.allow_omitted_members();
    const int version = data.get_int( "version" );
    if( version != 1 && version != 2 ) {
        data.throw_error( "Unsupported Immersion world simulation save version" );
    }
    if( data.has_member( "seeded_cities" ) ) {
        for( JsonObject row : data.get_array( "seeded_cities" ) ) {
            if( immersion_seeded_cities.size() >= immersion_population::seeded_city_cap ) {
                break;
            }
            tripoint_abs_omt pos;
            row.read( "position", pos );
            if( pos.z() == 0 ) {
                immersion_seeded_cities.insert( pos );
            }
        }
    }
    if( data.has_member( "city_population_progress" ) ) {
        for( JsonObject row : data.get_array( "city_population_progress" ) ) {
            if( immersion_seeded_cities.size() + immersion_city_progress.size() >=
                immersion_population::seeded_city_cap ) { break; }
            tripoint_abs_omt center;
            row.read( "position", center );
            population_progress state;
            state.target = std::clamp( row.get_int( "target", 0 ), 0, 32 );
            state.credited = std::clamp( row.get_int( "credited", 0 ), 0, state.target );
            row.read( "retry", state.retry );
            if( center.z() != 0 || state.target == 0 || immersion_seeded_cities.count( center ) ) {
                row.allow_omitted_members();
                continue;
            }
            if( row.has_member( "shelters" ) ) {
                for( JsonValue value : row.get_array( "shelters" ) ) {
                    if( state.shelters.size() >= 32 ) { break; }
                    tripoint_abs_omt site;
                    value.read( site );
                    if( site.z() == 0 && square_dist( site.xy(), center.xy() ) <= 16 ) {
                        state.shelters.insert( site );
                    }
                }
            }
            if( state.credited >= state.target ) {
                immersion_seeded_cities.insert( center );
            } else {
                immersion_city_progress.emplace( center, std::move( state ) );
            }
        }
    }
    data.read( "radio_last", survivor_radio_last );
    data.read( "radio_last_slot", survivor_radio_last_slot );
    if( data.has_member( "radio_recent" ) ) {
        for( JsonObject row : data.get_array( "radio_recent" ) ) {
            if( survivor_radio_recent.size() >= immersion_survivor_radio::recent_cap ) {
                break;
            }
            const std::string key = row.get_string( "key" );
            const int when = row.get_int( "when" );
            if( !key.empty() && key.size() <= 128 && when >= 0 ) {
                survivor_radio_recent.emplace_back( key, when );
            }
        }
    }
    if( data.has_member( "radio_rosters" ) ) {
        for( JsonObject row : data.get_array( "radio_rosters" ) ) {
            if( survivor_radio_rosters.size() >= immersion_region_cap ) {
                break;
            }
            point_abs_om region;
            row.read( "region", region );
            auto &ids = survivor_radio_rosters[region];
            for( int value : row.get_array( "ids" ) ) {
                const character_id id( value );
                if( ids.size() >= static_cast<size_t>( immersion_survivor_radio::roster_limit(
                            region.x(), region.y() ) ) ) {
                    break;
                }
                if( id.is_valid() && std::find( ids.begin(), ids.end(), id ) == ids.end() ) {
                    ids.push_back( id );
                }
            }
        }
    }
    if( data.has_member( "radio_meetings" ) ) {
        for( JsonObject row : data.get_array( "radio_meetings" ) ) {
            if( survivor_radio_meetings.size() >= immersion_actor_cap ) {
                break;
            }
            const character_id id( row.get_int( "id" ) );
            survivor_radio_meeting meeting;
            row.read( "position", meeting.position );
            row.read( "until", meeting.until );
            if( id.is_valid() ) {
                survivor_radio_meetings.emplace( id, meeting );
            }
        }
    }
    for( JsonObject row : data.get_array( "actors" ) ) {
        if( immersion_actors.size() >= immersion_actor_cap ) {
            break;
        }
        const character_id id( row.get_int( "id" ) );
        immersion_scavenger r;
        row.read( "position", r.position );
        row.read( "home", r.home );
        row.read( "route", r.route );
        row.read( "due", r.due );
        r.phase = row.get_int( "phase" );
        r.trips = std::max( 0, row.get_int( "trips", 0 ) );
        r.items = std::max( 0, row.get_int( "items", 0 ) );
        if( !id.is_valid() || r.position.z() != 0 || r.phase < 0 || r.phase > 3 ||
            r.route.size() > 169 ) {
            continue;
        }
        if( immersion_actors.emplace( id, r ).second ) {
            immersion_due.emplace( r.due, id );
        }
    }
    for( JsonObject row : data.get_array( "sites" ) ) {
        if( immersion_sites.size() >= immersion_site_cap ) {
            break;
        }
        tripoint_abs_omt pos;
        row.read( "position", pos );
        immersion_site site;
        site.actor = character_id( row.get_int( "actor" ) );
        row.read( "claimed", site.claimed );
        site.closed = row.get_bool( "closed", true );
        if( pos.z() == 0 && site.actor.is_valid() ) {
            immersion_sites.emplace( pos, site );
        }
    }
    if( data.has_member( "expedition_claims" ) ) {
        for( JsonObject row : data.get_array( "expedition_claims" ) ) {
            if( immersion_expeditions.size() >= immersion_actor_cap ) { break; }
            tripoint_abs_omt site;
            time_point until = calendar::before_time_starts;
            row.read( "position", site );
            row.read( "until", until );
            const character_id id( row.get_int( "id" ) );
            if( site.z() == 0 && immersion_actors.count( id ) && !immersion_sites.count( site ) &&
                !immersion_expedition_owner.count( id ) &&
                immersion_expeditions.emplace( site, immersion_expedition{ id, until } ).second ) {
                immersion_expedition_owner.emplace( id, site );
            }
        }
    }
    for( JsonObject row : data.get_array( "regions" ) ) {
        if( immersion_regions.size() >= immersion_region_cap ) {
            break;
        }
        point_abs_om pos;
        row.read( "position", pos );
        immersion_regions.emplace( pos, immersion_region{ std::max( 0, row.get_int( "trips", 0 ) ),
                                   std::max( 0, row.get_int( "items", 0 ) ) } );
    }
    if( version >= 2 && data.has_member( "settlements" ) ) {
        for( JsonObject row : data.get_array( "settlements" ) ) {
            if( immersion_settlements.size() >= immersion_settlement_cap ) {
                break;
            }
            tripoint_abs_omt pos;
            row.read( "position", pos );
            immersion_settlement r;
            r.kind = row.get_int( "kind" );
            r.residents = std::clamp( row.get_int( "residents", 0 ), 0, 512 );
            r.footprint = std::clamp( row.get_int( "footprint", 1 ), 1, 100 );
            r.defenses = std::clamp( row.get_int( "defenses", 0 ), 0, 100 );
            r.activity = std::clamp( row.get_int( "activity", 0 ), 0, 200 );
            r.pressure = std::clamp( row.get_int( "pressure", 0 ), 0, 100 );
            r.desired = std::clamp( row.get_int( "desired", 0 ), 0, 600 );
            r.dispatched = std::clamp( row.get_int( "dispatched", 0 ), 0, 600 );
            r.sieges = std::max( 0, row.get_int( "sieges", 0 ) );
            r.warned = row.get_bool( "warned", false );
            row.read( "census", r.census );
            row.read( "next_siege", r.next_siege );
            row.read( "mobilize_until", r.mobilize_until );
            row.read( "evacuate_until", r.evacuate_until );
            row.read( "siege_near_until", r.siege_near_until );
            row.read( "evacuation_target", r.evacuation_target );
            if( row.has_member( "storage_sites" ) ) {
                for( JsonValue tile : row.get_array( "storage_sites" ) ) {
                    if( r.storage_sites.size() >= 12 ) { break; }
                    tripoint_abs_ms coordinate;
                    tile.read( coordinate );
                    if( r.kind == 1 && project_to<coords::omt>( coordinate ) == pos ) {
                        r.storage_sites.insert( coordinate );
                    }
                }
            }
            if( row.has_member( "storage_avoid" ) ) {
                for( JsonValue tile : row.get_array( "storage_avoid" ) ) {
                    if( r.storage_avoid.size() >= 12 ) { break; }
                    tripoint_abs_ms coordinate;
                    tile.read( coordinate );
                    if( r.kind == 1 && project_to<coords::omt>( coordinate ) == pos ) {
                        r.storage_avoid.insert( coordinate );
                        r.storage_sites.erase( coordinate );
                    }
                }
            }
            if( row.has_member( "fixtures" ) ) {
                for( JsonObject entry : row.get_array( "fixtures" ) ) {
                    if( r.fixtures.size() >= immersion_community::facility_memory_cap ) { break; }
                    tripoint_abs_ms tile;
                    entry.read( "tile", tile );
                    remembered_fixture f;
                    f.furniture = entry.get_string( "furniture", "" );
                    f.floor = entry.get_string( "floor", "" );
                    f.missing = entry.get_bool( "missing", false );
                    f.project = entry.get_string( "project", "" );
                    const int kind = entry.get_int( "kind", 0 );
                    if( immersion_community::valid_facility( kind ) ) {
                        f.kind = static_cast<immersion_community::facility>( kind );
                    }
                    entry.read( "observed", f.observed );
                    f.completed_uses = std::clamp( entry.get_int( "completed_uses", 0 ), 0,
                                                  immersion_community::facility_completion_cap );
                    if( entry.has_member( "last_used" ) ) { entry.read( "last_used", f.last_used ); }
                    if( r.kind == 1 && project_to<coords::omt>( tile ) == pos &&
                        ( f.kind != immersion_community::facility::none ||
                          immersion_community::rebuildable_furniture( f.furniture ) ) &&
                        furn_str_id( f.furniture ).is_valid() && ter_str_id( f.floor ).is_valid() &&
                        f.project.size() <= 128 ) {
                        // Older records lack a category and observation time.
                        // Retain their rebuild identity, never claim fresh evidence.
                        if( !immersion_community::rebuildable_furniture( f.furniture ) ) {
                            f.project.clear();
                        }
                        r.fixtures.emplace( tile, f );
                    }
                }
            }
            if( row.has_member( "storage_kinds" ) ) {
                for( JsonObject entry : row.get_array( "storage_kinds" ) ) {
                    if( r.storage_kinds.size() >= 12 ) { break; }
                    tripoint_abs_ms tile;
                    entry.read( "tile", tile );
                    const int kind = entry.get_int( "kind", 0 );
                    if( r.storage_sites.count( tile ) && kind != 0 &&
                        immersion_community::valid_storage_kind( kind ) ) {
                        r.storage_kinds.emplace( tile, static_cast<immersion_community::storage_kind>( kind ) );
                    }
                }
            }
            if( pos.z() == 0 && r.kind >= 0 && r.kind <= 2 ) {
                immersion_settlements.emplace( pos, r );
            }
        }
    }
}


int overmapbuffer::immersion_siege_demand( int residents, int footprint, int activity )
{
    const int community = std::clamp( residents, 0, 512 ) * 2 +
                          std::clamp( footprint, 1, 100 );
    return std::clamp( community * ( 50 + std::clamp( activity, 0, 200 ) ) / 100, 5, 600 );
}

bool overmapbuffer::immersion_siege_enabled() const
{
    return get_option<bool>( "IMM_LIVING_WORLD" ) && get_option<bool>( "IMM_HORDE_MIGRATION" ) &&
           get_option<bool>( "WANDER_SPAWNS" ) && get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) &&
           get_option<bool>( "IMM_LONG_SIEGE" );
}

bool overmapbuffer::immersion_can_materialize( time_point now )
{
    if( immersion_spawn_window == calendar::before_time_starts || now < immersion_spawn_window ||
        now - immersion_spawn_window >= 150_seconds ) {
        immersion_spawn_window = now;
        immersion_spawned = 0;
        // Count only once per wave window, with early exit even on crowded maps.
        int active = 0;
        for( monster &mon : g->all_monsters() ) {
            if( !mon.is_dead_state() && ++active >= 80 ) {
                break;
            }
        }
        immersion_spawn_limit = std::clamp( 80 - active, 0, 40 );
    }
    return immersion_spawned < immersion_spawn_limit;
}

void overmapbuffer::immersion_materialized()
{
    ++immersion_spawned;
}

bool overmapbuffer::immersion_split_population( mongroup &group, unsigned int batch )
{
    if( batch == 0 || group.immersion_member_count() <= batch ) {
        return batch > 0;
    }
    const auto it = overmaps.find( project_to<coords::om>( group.abs_pos.xy() ) );
    if( it == overmaps.end() ) {
        return false;
    }
    mongroup remaining = group;
    if( group.monsters.empty() ) {
        remaining.population -= batch;
        group.population = batch;
    } else {
        remaining.monsters.erase( remaining.monsters.begin(), remaining.monsters.begin() + batch );
        group.monsters.erase( group.monsters.begin() + batch, group.monsters.end() );
        remaining.population = static_cast<unsigned int>( remaining.monsters.size() );
        group.population = static_cast<unsigned int>( group.monsters.size() );
    }
    it->second->zg.emplace( remaining.rel_pos(), std::move( remaining ) );
    return true;
}

std::optional<tripoint_abs_omt> overmapbuffer::immersion_shelter_near( character_id id,
        const tripoint_abs_omt &from, const tripoint_abs_omt &player ) const
{
    if( !get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) ) {
        return std::nullopt;
    }
    const auto actor = immersion_actors.find( id );
    if( actor == immersion_actors.end() ) {
        return std::nullopt;
    }
    const auto home = immersion_settlements.find( actor->second.home );
    const int own_size = home == immersion_settlements.end() ? 0 : home->second.residents;
    std::optional<tripoint_abs_omt> best;
    int best_size = own_size;
    for( const auto &entry : immersion_settlements ) {
        const auto &r = entry.second;
        if( r.kind != 1 || r.residents <= best_size || r.residents >= 40 || r.evacuate_until > calendar::turn || rl_dist( from.xy(), entry.first.xy() ) > 6 ||
            project_to<coords::om>( from.xy() ) != project_to<coords::om>( entry.first.xy() ) ||
            immersion_near_player( entry.first, player ) ) {
            continue;
        }
        best = entry.first;
        best_size = r.residents;
    }
    return best;
}

void overmapbuffer::immersion_census( overmap &om, time_point now )
{
    struct snapshot {
        int kind = 0;
        int residents = 0;
        int footprint = 1;
        int defenses = 0;
        int supplies = 0; // readiness proxy only
        immersion_life::reserves shared_storage;
        immersion_life::reserves member_private;
        immersion_life::reserves member_credit;
        immersion_life::reserves resident_credit;
        std::array<int, immersion_community::facility_count> facilities{};
        bool dangerous = false;
        int observed_residents = 0;
        std::vector<immersion_community::member> members;
        // Ephemeral pointers from this census only; never serialized or kept
        // after the observed roster is published.
        std::map<int, npc *> active_members;
        std::map<tripoint_abs_ms, remembered_fixture> observed_fixtures;
    };
    std::map<tripoint_abs_omt, snapshot> observed;
    size_t camps_checked = 0;
    for( basecamp &camp : om.camps ) {
        if( ++camps_checked > 64 ) {
            break;
        }
        const tripoint_abs_omt pos = camp.camp_omt_pos();
        if( pos.z() != 0 ) {
            continue;
        }
        snapshot &s = observed[pos];
        s.footprint = 1 + static_cast<int>( std::min<size_t>( 30, camp.directions.size() ) );
        s.defenses = static_cast<int>( std::min<size_t>( 50, camp.fortifications.size() ) ) * 2;
        if( const faction *fac = g->faction_manager_ptr->get( camp.get_owner(), false ) ) {
            // Faction food is shared, so use it only as a coarse readiness signal.
            s.supplies = fac->consumes_food ? std::clamp<int>( fac->food_supply().kcal() / 2500, 0, 10000 ) : 10000;
        }
    }

    // Refugee hubs are protected authored sites. Their actual loaded NPCs are
    // counted, but strategic activity also reflects their existing infrastructure.
    for( const auto &entry : immersion_settlements ) {
        if( entry.second.kind == 2 && project_to<coords::om>( entry.first.xy() ) == om.pos() ) {
            snapshot &s = observed[entry.first];
            s.kind = 2;
            s.footprint = 15;
            s.defenses = 60;
            s.supplies = 10000;
        }
    }
    if( immersion_census_due.count( om.pos() ) == 0 ) {
        size_t placements = 0;
        for( const auto &entry : om.overmap_special_placements ) {
            if( ++placements > 4096 ) {
                break;
            }
            if( entry.first.z() == 0 && om.ter( entry.first )->get_type_id().str() == "evac_center_13" ) {
                const tripoint_abs_omt pos = project_combine( om.pos(), entry.first );
                snapshot &s = observed[pos];
                s.kind = 2;
                s.footprint = 15;
                s.defenses = 60;
                s.supplies = 10000;
            }
        }
    }

    std::set<tripoint_abs_ms> counted_shared_tiles;
    std::map<tripoint_abs_omt, npc *> reporters;
    std::set<tripoint_abs_ms> counted_doors;
    std::set<tripoint_abs_ms> counted_facilities;
    const auto actual_supplies = [&]( npc &who, const tripoint_abs_omt &home, snapshot &s ) {
        auto reserves = immersion_life::carried( who );
        const diag_value *community = who.maybe_get_value( immersion_life::community_key );
        const bool member = community && community->is_tripoint() &&
                            project_to<coords::omt>( community->tripoint() ) == home;
        const bool eligible = member && who.is_active() && !who.is_enemy() && !who.in_sleep_state() &&
                              who.immersion_safe() && !who.has_companion_mission() &&
                              who.get_hunger() < 100 && who.get_thirst() < 80;
        const auto intent = immersion_autonomy::intended_goal( who );
        const bool available = eligible && !who.activity && !who.immersion_fetching() &&
                               intent == immersion_autonomy::goal::none;
        const int motivation = immersion_humanity::has_habit( who.getID().get_value(),
                               immersion_humanity::habit::hardworking ) ? 1 : 0;
        immersion_community::member candidate{ who.getID().get_value(), immersion_life::role( who ),
                              immersion_life::need::none, available, motivation, {} };
        const auto measured = [&]( const char *id ) {
            return std::clamp( static_cast<int>( who.get_skill_level( skill_id( id ) ) ), 0, 10 );
        };
        using immersion_life::need;
        candidate.skill[static_cast<std::size_t>( need::water )] = measured( "survival" );
        candidate.skill[static_cast<std::size_t>( need::food )] =
            std::max( measured( "survival" ), measured( "cooking" ) );
        candidate.skill[static_cast<std::size_t>( need::medicine )] = measured( "firstaid" );
        candidate.skill[static_cast<std::size_t>( need::tools )] =
            std::max( measured( "mechanics" ), measured( "fabrication" ) );
        candidate.skill[static_cast<std::size_t>( need::materials )] = measured( "fabrication" );
        for( const need resource : { need::water, need::food, need::medicine, need::tools, need::materials } ) {
            candidate.priority[static_cast<std::size_t>( resource )] =
                immersion_life::work_priority( who, resource );
        }
        if( member && who.is_active() ) {
            if( const auto *board = immersion_community_view( who ) ) {
                const auto previous = std::find_if( board->jobs.begin(), board->jobs.end(),
                    [&]( const immersion_community::member &m ) { return m.id == candidate.id; } );
                if( previous != board->jobs.end() ) {
                    candidate.previous_job = previous->job;
                }
            }
            if( candidate.previous_job == need::none ) {
                candidate.previous_job = immersion_life::work_ticket( who, to_turn<int>( now ), eligible );
            }
            if( eligible && candidate.previous_job != need::none &&
                who.maybe_get_value( immersion_living_world::return_key ) &&
                immersion_life::surplus( reserves, candidate.previous_job ) ) {
                candidate.committed_job = candidate.previous_job;
            }
            const int selected = immersion_autonomy::number( who, immersion_life::need_key );
            if( eligible && ( who.activity ||
                immersion_autonomy::number( who, immersion_autonomy::deadline_key ) >
                immersion_autonomy::now() ) && selected >= 0 &&
                selected <= static_cast<int>( need::water ) &&
                immersion_community::matches_commitment( candidate.previous_job, intent,
                    static_cast<need>( selected ) ) ) {
                candidate.committed_job = candidate.previous_job;
            }
            // Native pickup continuation has no autonomy goal or activity id.
            // Count it only when the real selected item matches the earlier job.
            if( eligible && candidate.previous_job != need::none &&
                selected == static_cast<int>( candidate.previous_job ) && who.immersion_fetching_supply() ) {
                candidate.committed_job = candidate.previous_job;
            }
            s.active_members.emplace( who.getID().get_value(), &who );
        }
        if( member ) { s.members.push_back( candidate ); }
        map &here = get_map();
        const diag_value *stock = who.maybe_get_value( immersion_living_world::stockpile_key );
        const std::string owner = std::to_string( who.getID().get_value() );
        const std::string community_tag = immersion_living_world::community_stockpile( home.x(), home.y(), home.z() );
        std::set<tripoint_abs_ms> checked_stock;
        const auto count_storage = [&]( const tripoint_bub_ms &tile ) {
            if( !here.inbounds( tile ) || here.has_flag( ter_furn_flag::TFLAG_SEALED, tile ) ||
                project_to<coords::omt>( here.get_abs( tile ) ) != home ||
                !checked_stock.insert( here.get_abs( tile ) ).second ) {
                return;
            }
            const bool shared = member && who.is_active() && who.pos_abs_omt() == home &&
                                who.sees( here, tile ) &&
                                immersion_storage_allowed( who, here.get_abs( tile ) ) &&
                                counted_shared_tiles.insert( here.get_abs( tile ) ).second;
            for( const item &it : here.i_at( tile ) ) {
                if( it.mission_id >= 0 || !immersion_autonomy::safe_supply_activity( it ) ||
                    !it.get_old_owner().is_null() ||
                    it.get_owner().is_null() || immersion_life::prototype( it.typeId().str() ) ) {
                    continue;
                }
                const std::string tag = it.get_var( immersion_living_world::stockpile_key );
                const bool communal = shared && tag == community_tag;
                if( !( ( it.get_owner() == who.get_fac_id() && tag == owner ) || communal ) ) {
                    continue;
                }
                using immersion_life::need;
                const int n = immersion_life::item_portions( it );
                immersion_life::reserves amount;
                if( immersion_life::matches( need::food, it ) &&
                    ( !who.is_active() || who.will_eat( it ).success() ) ) {
                    amount.food = n;
                }
                if( immersion_life::transferable_drink( it, it.get_owner() ) &&
                    ( !who.is_active() || who.will_eat( *it.all_items_top().front() ).success() ) ) {
                    amount.water = immersion_life::item_portions( *it.all_items_top().front() );
                } else if( immersion_life::drink_candidate( it ) &&
                           ( !who.is_active() || who.will_eat( it ).success() ) ) {
                    amount.water = n;
                }
                amount.medicine = immersion_life::matches( need::medicine, it ) ? n : 0;
                amount.tools = immersion_life::matches( need::tools, it ) ? 1 : 0;
                amount.materials = immersion_life::matches( need::materials, it ) ? n : 0;
                if( communal ) {
                    immersion_community::add_reserves( s.shared_storage, amount );
                } else {
                    immersion_community::add_reserves( reserves, amount );
                }
            }
        };
        if( stock && stock->is_tripoint() && here.inbounds( stock->tripoint() ) ) {
            count_storage( here.get_bub( stock->tripoint() ) );
        }
        if( who.is_active() && who.pos_abs_omt() == home && member ) {
            for( const tripoint_abs_ms &absolute : immersion_storage_sites( who ) ) {
                if( here.inbounds( absolute ) ) {
                    const auto tile = here.get_bub( absolute );
                    if( who.sees( here, tile ) ) { count_storage( tile ); }
                }
            }
            for( const tripoint_bub_ms &tile : here.points_in_radius( who.pos_bub(), 6 ) ) {
                if( here.inbounds( tile ) && who.sees( here, tile ) && !here.i_at( tile ).empty() ) {
                    count_storage( tile );
                }
            }
        }
        const auto credit = immersion_community::private_credit( reserves );
        immersion_community::add_reserves( s.resident_credit, credit );
        if( member ) {
            immersion_community::add_reserves( s.member_private, reserves );
            immersion_community::add_reserves( s.member_credit, credit );
        }
        if( who.is_active() && who.pos_abs_omt() == home &&
            ( !stock || !stock->is_tripoint() || here.inbounds( stock->tripoint() ) ) ) {
            ++s.observed_residents;
            s.dangerous = s.dangerous || !who.immersion_safe();
            for( const tripoint_bub_ms &door : here.points_in_radius( who.pos_bub(), 6 ) ) {
                if( here.inbounds( door ) && project_to<coords::omt>( here.get_abs( door ) ) == home &&
                    who.sees( here, door ) ) {
                    if( !here.is_outside( door ) ) {
                        const auto tile = here.get_abs( door );
                        const std::string fid = here.has_furn( door ) ?
                            here.furn( door ).id().str() : std::string();
                        auto kind = immersion_community::facility::none;
                        if( here.has_furn( door ) ) {
                            kind = immersion_community::classify( fid,
                                static_cast<bool>( here.furn( door ).obj().workbench ),
                                here.has_flag_furn( ter_furn_flag::TFLAG_CAN_SIT, door ) );
                            if( kind == immersion_community::facility::none &&
                                here.has_flag_furn( ter_furn_flag::TFLAG_CONTAINER, door ) ) {
                                kind = immersion_community::facility::storage;
                            }
                            if( kind != immersion_community::facility::none &&
                                counted_facilities.insert( tile ).second ) {
                                ++s.facilities[static_cast<std::size_t>( kind )];
                            }
                        }
                        const auto settlement = immersion_settlements.find( home );
                        const bool previously_seen = settlement != immersion_settlements.end() &&
                                                     settlement->second.fixtures.count( tile );
                        if( member && ( previously_seen ||
                            kind != immersion_community::facility::none ||
                            immersion_community::rebuildable_furniture( fid ) ) &&
                            s.observed_fixtures.size() < 2 * immersion_community::facility_memory_cap ) {
                            s.observed_fixtures.emplace( tile, remembered_fixture{
                                fid, here.ter( door ).id().str(), false, "", kind, now } );
                        }
                    }
                    const auto change = immersion_doors::change_for( here.ter( door ).id() );
                    bool exterior = false;
                    if( change ) {
                        for( const auto &stand : closest_points_first( door, 1 ) ) {
                            if( immersion_doors::correct_side( here, stand, door ) ) {
                                exterior = true;
                                break;
                            }
                        }
                    }
                    if( change && exterior && counted_doors.insert( here.get_abs( door ) ).second ) {
                        s.defenses = std::min( 100, s.defenses +
                            immersion_community::entrance_defense( true, !change->locking,
                                here.get_map_damage( door ) ) );
                    }
                }
            }
        }
    };
    std::set<character_id> counted;
    // Only actual enrolled NPCs may establish an independent shelter. Their
    // existing identities/positions are never duplicated or assigned to players.
    for( const auto &entry : immersion_actors ) {
        const immersion_scavenger &r = entry.second;
        if( project_to<coords::om>( r.home.xy() ) != om.pos() || r.home.z() != 0 ||
            immersion_sites.count( r.home ) == 0 || om.find_camp( r.home.xy() ) ) {
            continue;
        }
        const shared_ptr_fast<npc> who = immersion_find_actor( entry.first, r.position );
        if( !who || !immersion_independent( *who, true ) ) {
            continue;
        }
        if( r.home != r.position && ( ( r.trips == 0 && r.phase == 3 ) ||
            ( who->maybe_get_value( "imm_evac_destination" ) &&
              !who->maybe_get_value( "imm_evac_departure" ) ) ) ) {
            continue; // travelling to a new home, not there yet
        }
        if( observed.count( r.home ) && observed.at( r.home ).kind != 1 ) {
            continue;
        }
        snapshot &s = observed[r.home];
        s.kind = 1;
        ++s.residents;
        actual_supplies( *who, r.home, s );
        if( who->pos_abs_omt() == r.home && survivor_radio_eligible( *who ) ) {
            reporters.emplace( r.home, &*who );
        }
        counted.insert( who->getID() );
    }
    size_t npcs_checked = 0;
    for( const auto &who : om.get_npcs() ) {
        if( ++npcs_checked > 512 ) {
            break;
        }
        if( !who || who->is_dead_state() || who->marked_for_death || who->is_hallucination() ) {
            continue;
        }
        if( who->assigned_camp ) {
            auto camp = observed.find( *who->assigned_camp );
            if( camp != observed.end() && camp->second.kind == 0 ) {
                ++camp->second.residents;
            }
            continue;
        }
        // A recently established local community is actual NPC membership,
        // not a new offscreen actor. Count only real members at their home,
        // once, with no location generation or private inventory simulation.
        if( !counted.count( who->getID() ) && immersion_independent( *who, true ) ) {
            const diag_value *community = who->maybe_get_value( immersion_life::community_key );
            const diag_value *home = who->maybe_get_value( immersion_autonomy::home_key );
            if( community && community->is_tripoint() && home && home->is_tripoint() ) {
                const auto place = project_to<coords::omt>( community->tripoint() );
                if( place == project_to<coords::omt>( home->tripoint() ) &&
                    place.z() == 0 && project_to<coords::om>( place.xy() ) == om.pos() &&
                    !om.find_camp( place.xy() ) &&
                    ( !observed.count( place ) || observed.at( place ).kind == 1 ) ) {
                    const point_om_omt local = project_remain<coords::om>( place.xy() ).remainder;
                    if( immersion_ordinary_site( om.ter( { local, 0 } ) ) ) {
                        snapshot &s = observed[place];
                        s.kind = 1;
                        ++s.residents;
                        actual_supplies( *who, place, s );
                        if( survivor_radio_eligible( *who ) ) {
                            reporters.emplace( place, &*who );
                        }
                        counted.insert( who->getID() );
                    }
                }
            }
        }
        for( auto &entry : observed ) {
            if( entry.second.kind == 2 && rl_dist( who->pos_abs_omt().xy(), entry.first.xy() ) <= 6 ) {
                ++entry.second.residents;
                break;
            }
        }
    }

    // Remove abandoned shelters/camps only when their owning region is observed.
    // Pending hordes are not deleted; they simply expire and resume wandering.
    for( auto it = immersion_settlements.begin(); it != immersion_settlements.end(); ) {
        if( project_to<coords::om>( it->first.xy() ) == om.pos() &&
            !observed.count( it->first ) && camps_checked <= 64 && npcs_checked <= 512 ) {
            // A local-only resident may cross the regional boundary on an
            // excursion. Keep stored identities temporarily without publishing
            // stale residents, inventory, work or siege targets.
            if( it->second.kind == 1 && now >= it->second.census &&
                now - it->second.census <= 1_days &&
                ( !it->second.fixtures.empty() || !it->second.storage_sites.empty() ) ) {
                it->second.community.reset();
                it->second.communal_need = immersion_life::need::none;
                it->second.residents = 0;
                ++it;
            } else {
                it = immersion_settlements.erase( it );
            }
        } else {
            ++it;
        }
    }
    for( auto &entry : observed ) {
        const tripoint_abs_omt &pos = entry.first;
        snapshot &s = entry.second;
        immersion_community::add_reserves( s.member_private, s.shared_storage );
        immersion_community::add_reserves( s.member_credit, s.shared_storage );
        immersion_community::add_reserves( s.resident_credit, s.shared_storage );
        if( s.kind == 1 ) {
            s.supplies = std::min( 10000, std::min( s.resident_credit.food, s.resident_credit.water ) );
        }
        if( immersion_settlements.size() >= immersion_settlement_cap &&
            immersion_settlements.count( pos ) == 0 ) {
            continue;
        }
        immersion_settlement &r = immersion_settlements[pos];
        r.kind = s.kind;
        if( s.kind == 1 ) {
            for( const auto &entry : s.observed_fixtures ) {
                const auto &tile = entry.first;
                const auto &current = entry.second;
                auto previous = r.fixtures.find( tile );
                const bool recognized = current.kind != immersion_community::facility::none ||
                    immersion_community::rebuildable_furniture( current.furniture );
                const auto change = immersion_community::observe_fixture( recognized,
                    current.furniture.empty(), previous != r.fixtures.end() &&
                    previous->second.floor == current.floor, previous != r.fixtures.end() );
                switch( change ) {
                    case immersion_community::fixture_change::remember:
                        if( previous != r.fixtures.end() ) {
                            const bool same_identity = previous->second.furniture == current.furniture &&
                                previous->second.floor == current.floor && previous->second.kind == current.kind;
                            const int uses = same_identity ? previous->second.completed_uses : 0;
                            const auto last_used = same_identity ? previous->second.last_used : calendar::before_time_starts;
                            previous->second = current;
                            previous->second.completed_uses = uses;
                            previous->second.last_used = last_used;
                        } else {
                            if( r.fixtures.size() >= immersion_community::facility_memory_cap ) {
                                const auto stale = std::find_if( r.fixtures.begin(), r.fixtures.end(),
                                    [&]( const auto &known ) {
                                        const auto status = immersion_community::memory_state( to_turn<int>( now ),
                                            to_turn<int>( known.second.observed ), known.second.missing );
                                        return known.second.project.empty() &&
                                            !( known.second.missing && immersion_community::rebuildable_furniture(
                                                known.second.furniture ) ) &&
                                            ( status == immersion_community::facility_state::stale ||
                                              status == immersion_community::facility_state::unknown );
                                    } );
                                if( stale != r.fixtures.end() ) { r.fixtures.erase( stale ); }
                            }
                            if( r.fixtures.size() < immersion_community::facility_memory_cap ) {
                                r.fixtures.emplace( tile, current );
                            }
                        }
                        break;
                    case immersion_community::fixture_change::missing:
                        previous->second.missing = true;
                        previous->second.observed = current.observed;
                        if( get_map().inbounds( tile ) &&
                            !get_map().partial_con_at( get_map().get_bub( tile ) ) ) {
                            previous->second.project.clear();
                        }
                        break;
                    case immersion_community::fixture_change::forget:
                        if( previous != r.fixtures.end() ) { r.fixtures.erase( previous ); }
                        break;
                }
            }
        } else {
            r.fixtures.clear();
        }
        r.residents = std::min( 512, s.residents );
        r.footprint = s.footprint;
        if( s.kind != 1 || s.observed_residents > 0 ) {
            r.defenses = s.defenses;
        }
        r.communal_need = s.kind == 1 && s.observed_residents == s.residents ?
                          immersion_life::community_shortage( s.resident_credit, s.residents ) : immersion_life::need::none;
        const int members = static_cast<int>( s.members.size() );
        if( s.kind == 1 && s.observed_residents == s.residents && members >= 2 &&
            r.evacuate_until <= now && r.siege_near_until <= now ) {
            community_view updated{ members, s.member_private,
                          immersion_community::assign( s.member_credit, s.members ), now,
                          s.shared_storage, s.facilities, s.defenses, s.dangerous, {}, {}, s.member_credit };
            if( r.community && r.community->jobs.size() == updated.jobs.size() &&
                std::equal( r.community->jobs.begin(), r.community->jobs.end(), updated.jobs.begin(),
                    []( const immersion_community::member &a, const immersion_community::member &b ) {
                        return a.id == b.id;
                    } ) && r.community->observed <= now ) {
                // Compare the same observed group only, never extrapolate
                // incomplete, stale or differently populated snapshots.
                const int elapsed = to_minutes<int>( now - r.community->observed );
                updated.food_forecast = immersion_community::forecast( updated.work_supplies.food,
                    r.community->work_supplies.food, elapsed );
                updated.water_forecast = immersion_community::forecast( updated.work_supplies.water,
                    r.community->work_supplies.water, elapsed );
            }
            // Publish assignment changes, not a periodic full planner wakeup.
            // Do not cancel native activity or erase a task-specific retry.
            for( const auto &job : updated.jobs ) {
                const auto resident = s.active_members.find( job.id );
                if( resident == s.active_members.end() ) { continue; }
                npc &actor = *resident->second;
                const int previous = immersion_autonomy::number( actor, immersion_npc_brain::community_job_key, 0 );
                const auto prior_ticket = immersion_life::work_ticket( actor, to_turn<int>( now ), true );
                const bool revalidate = actor.maybe_get_value( immersion_life::work_local_pending_key ) != nullptr;
                immersion_life::publish_work_ticket( actor, job.job, pos, to_turn<int>( now ), job.requested );
                if( ( job.job != immersion_life::need::none && ( prior_ticket != job.job || revalidate ) ) ||
                    previous < 0 || previous > static_cast<int>( immersion_life::need::water ) ||
                    immersion_community::assignment_changed( static_cast<immersion_life::need>( previous ), job.job ) ) {
                    actor.set_value( immersion_autonomy::next_key, immersion_autonomy::now() );
                    actor.set_value( "imm_stock_work_changed", 1 );
                    actor.remove_value( immersion_npc_brain::scavenge_next_key );
                }
            }
            r.community = std::move( updated );
        } else {
            // A partial census may not continue issuing work based on a
            // missing/departed resident or stale inventory.
            for( const auto &resident : s.active_members ) {
                npc &actor = *resident.second;
                if( immersion_life::work_ticket( actor, to_turn<int>( now ), true ) !=
                    immersion_life::need::none && r.evacuate_until <= now && r.siege_near_until <= now ) {
                    // Preserve the finite request for a later regional route,
                    // but suspend local authorization until a complete census.
                    if( !actor.maybe_get_value( immersion_life::work_local_pending_key ) ) {
                        actor.set_value( immersion_life::work_local_pending_key, 1 );
                        actor.set_value( immersion_autonomy::next_key, immersion_autonomy::now() );
                        actor.set_value( "imm_stock_work_changed", 1 );
                    }
                } else if( actor.maybe_get_value( immersion_npc_brain::community_job_key ) ) {
                    immersion_life::clear_work_ticket( actor );
                    actor.set_value( immersion_autonomy::next_key, immersion_autonomy::now() );
                    actor.set_value( "imm_stock_work_changed", 1 );
                }
            }
            r.community.reset();
        }
        int noise = 0;
        for( int x = -3; x <= 3; ++x ) {
            for( int y = -3; y <= 3; ++y ) {
                auto n = immersion_noise.find( pos + point_rel_omt( x, y ) );
                if( n != immersion_noise.end() ) {
                    noise = std::min( 100, noise + n->second );
                    // Every neighboring settlement may hear the same real noise.
                }
            }
        }
        const int raw_activity = std::clamp( r.residents * 3 + r.footprint * 4 + noise, 0, 200 );
        const int raw_pressure = r.residents == 0 ? 0 :
                                 std::clamp( 100 - 30 * s.supplies / r.residents - r.defenses / 2, 0, 100 );
        r.activity = ( r.activity * 2 + raw_activity ) / 3;
        r.pressure = ( r.pressure * 2 + raw_pressure ) / 3;
        r.census = now;
        const auto reporter = reporters.find( pos );
        if( r.kind == 1 && r.residents >= 2 && reporter != reporters.end() ) {
            // No claim about hidden stockpiles outside the loaded map.
            if( reporter->second->is_active() && get_map().inbounds( pos ) &&
                s.observed_residents == s.residents ) {
                if( s.resident_credit.water < r.residents * 2 ) {
                    immersion_life::record( *reporter->second, immersion_life::event_kind::settlement_water, pos );
                }
                if( s.resident_credit.food < r.residents * 2 ) {
                    immersion_life::record( *reporter->second, immersion_life::event_kind::settlement_shortage, pos );
                }
            }
            if( immersion_siege_enabled() && r.siege_near_until > now ) {
                immersion_life::record( *reporter->second, immersion_life::event_kind::siege_near, pos );
            }
        }
        // Never target empty camps or solitary shelters. Hubs represent real
        // infrastructure, even if not all their scripted NPCs have materialized.
        const bool eligible = r.kind == 2 || r.residents >= 2;
        if( !immersion_siege_enabled() || !eligible ) {
            r.mobilize_until = calendar::turn_zero;
            r.desired = 0;
            continue;
        }
        if( r.mobilize_until > now ) {
            continue;
        }
        const time_duration grace = r.kind == 2 ? 20_days : 12_days;
        if( now - calendar::start_of_cataclysm < grace || now < r.next_siege ) {
            continue;
        }
        // A six-hour census is not an attack roll per turn. Population, size,
        // sustained noise and actual nearby hordes determine the event.
        r.desired = immersion_siege_demand( r.residents, r.footprint, r.activity );
        const int chance = std::clamp( 32 - r.desired / 10, 4, 32 );
        r.next_siege = now + 1_days;
        if( !one_in( chance ) ) {
            continue;
        }
        r.dispatched = 0;
        r.warned = false;
        r.mobilize_until = now + 2_days;
        // Cooldown is committed on the first actual dispatched group, not a roll.
    }
}

void overmapbuffer::immersion_route_horde( mongroup &group, time_point now )
{
    if( !immersion_siege_enabled() || group.immersion_siege_active( now ) ) {
        return;
    }
    const size_t members = group.immersion_member_count();
    if( members == 0 ) {
        return;
    }
    // Choose one reachable nearby settlement. Never reserve the same group twice;
    // the tag and target persist with the actual group, not in a synthetic army.
    auto chosen = immersion_settlements.end();
    int nearest = 61;
    for( auto it = immersion_settlements.begin(); it != immersion_settlements.end(); ++it ) {
        const immersion_settlement &r = it->second;
        if( r.mobilize_until <= now || r.desired <= r.dispatched ||
            immersion_survivor_radio::dispatchable_population( members, r.desired - r.dispatched,
                    group.monsters.empty() ) == 0 ||
            now - r.census > 1_days ) {
            continue;
        }
        const point_abs_sm center = project_to<coords::sm>( it->first.xy() );
        const int distance = rl_dist( center, group.abs_pos.xy() );
        if( distance < nearest && distance >= 4 ) {
            nearest = distance;
            chosen = it;
        }
    }
    if( chosen == immersion_settlements.end() ) {
        return;
    }
    immersion_settlement &r = chosen->second;
    const point_abs_sm center = project_to<coords::sm>( chosen->first.xy() );
    const point_rel_sm delta = group.abs_pos.xy() - center;
    const int perimeter = r.kind == 2 ? 12 : 4;
    // Refugee centers are not directly targeted; hordes approach the outside.
    point_abs_sm destination = center;
    if( r.kind == 2 ) {
        if( std::abs( delta.x() ) >= std::abs( delta.y() ) ) {
            destination += point_rel_sm( delta.x() >= 0 ? perimeter : -perimeter, 0 );
        } else {
            destination += point_rel_sm( 0, delta.y() >= 0 ? perimeter : -perimeter );
        }
    }
    const auto om = overmaps.find( project_to<coords::om>( destination ) );
    if( om == overmaps.end() ) {
        return;
    }
    const point_om_omt local = project_remain<coords::om>( project_to<coords::omt>( destination ) ).remainder;
    if( is_water_body( om->second->ter( { local, 0 } ) ) ) {
        return;
    }
    const size_t dispatched = immersion_survivor_radio::dispatchable_population(
                                  members, r.desired - r.dispatched, group.monsters.empty() );
    if( dispatched == 0 || ( dispatched < members &&
        !immersion_split_population( group, static_cast<unsigned int>( dispatched ) ) ) ) {
        return;
    }
    group.immersion_siege_target = destination;
    group.immersion_siege_until = to_turn<int>( r.mobilize_until + 2_days );
    group.set_target( destination );
    group.set_interest( 100 );
    if( r.dispatched == 0 ) {
        if( r.sieges < std::numeric_limits<int>::max() ) {
            ++r.sieges;
        }
        r.next_siege = now + ( r.kind == 2 ? 21_days : r.desired >= 100 ? 18_days : 10_days );
    }
    r.dispatched += static_cast<int>( dispatched );
}

void overmapbuffer::advance_immersion_regions( time_point now, const tripoint_abs_omt &player )
{
    const bool migration = get_option<bool>( "IMM_HORDE_MIGRATION" ) &&
                           get_option<bool>( "WANDER_SPAWNS" );
    const bool settlements = get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" );
    if( ( !migration && !settlements ) || immersion_loaded_regions.empty() ) {
        return;
    }
    if( now - immersion_noise_since >= 1_days ) {
        immersion_noise.clear();
        immersion_noise_since = now;
    }
    // One already-loaded region per slice, with ordered round-robin selection.
    auto region = immersion_region_cursor ? immersion_loaded_regions.upper_bound( *immersion_region_cursor ) :
                  immersion_loaded_regions.begin();
    if( region == immersion_loaded_regions.end() ) {
        region = immersion_loaded_regions.begin();
    }
    immersion_region_cursor = *region;
    auto loaded = overmaps.find( *region );
    if( loaded == overmaps.end() ) {
        return;
    }
    overmap &om = *loaded->second;
    if( settlements && ( !immersion_census_due.count( *region ) ||
                         immersion_census_due.at( *region ) <= now ) ) {
        immersion_census( om, now );
        immersion_census_due[*region] = now + 6_hours;
    }
    // Only warn when the player is near the settlement and at least one real
    // group has been dispatched. No world-wide alerts or invented enemies.
    if( immersion_siege_enabled() ) {
        for( auto &entry : immersion_settlements ) {
            immersion_settlement &r = entry.second;
            if( r.dispatched > 0 && !r.warned && r.mobilize_until + 2_days > now &&
                rl_dist( player.xy(), entry.first.xy() ) <= 3 ) {
                add_msg( m_warning, _( "The settlement's activity has drawn infected from the surrounding area." ) );
                r.warned = true;
            }
        }
    }
    if( !migration ) {
        return;
    }
    const point_abs_sm player_sm = project_to<coords::sm>( player.xy() );
    auto it = om.zg.begin();
    if( immersion_group_cursor.count( *region ) ) {
        const tripoint_om_sm key = immersion_group_cursor.at( *region );
        it = om.zg.lower_bound( key );
        size_t skipped = 0;
        const size_t offset = std::min<size_t>( immersion_group_offset[*region], 1024 );
        if( immersion_group_offset[*region] > 1024 ) {
            // Extremely dense stacked buckets are handed back to the next pass;
            // avoid an unbounded linear resume cost.
            it = om.zg.upper_bound( key );
        }
        while( it != om.zg.end() && it->first == key && skipped < offset ) {
            ++it;
            ++skipped;
        }
    }
    // Process at most 128 keys and 16 eligible moves. Continue at the next key
    // on the next visit; no iteration through every horde on each game turn.
    int scanned = 0;
    int moved = 0;
    while( it != om.zg.end() && scanned < 128 && moved < 16 ) {
        auto current = it++;
        if( !immersion_group_cursor.count( *region ) ||
            immersion_group_cursor.at( *region ) != current->first ) {
            immersion_group_cursor[*region] = current->first;
            immersion_group_offset[*region] = 0;
        }
        ++immersion_group_offset[*region];
        ++scanned;
        mongroup &group = current->second;
        if( !group.immersion_migrates() || group.immersion_due_turn > to_turn<int>( now ) ) {
            continue;
        }
        ++moved;
        group.immersion_due_turn = to_turn<int>( now + 1_hours );
        immersion_route_horde( group, now );
        if( rl_dist( group.abs_pos.xy(), player_sm ) <= MAPSIZE * 2 ) {
            continue; // near-player motion belongs to vanilla
        }
        const bool siege = group.immersion_siege_active( now );
        if( siege ) {
            group.set_target( group.immersion_siege_target );
            group.set_interest( 100 );
        } else {
            if( group.immersion_siege_until != 0 ) {
                group.immersion_siege_until = 0;
                group.set_interest( 15 );
            }
            group.dec_interest( 4 );
            if( group.abs_pos.xy() == group.target || group.interest <= 15 ) {
                // Coarse dispersed wandering across loaded borders; vanilla
                // noise targets remain authoritative until interest decays.
                group.set_target( group.abs_pos.xy() + point_rel_sm( rng( -20, 20 ), rng( -20, 20 ) ) );
                group.set_interest( 45 );
            }
        }
        // Coarse movement at most four cardinal submap steps per scheduled hour.
        // At an unloaded boundary stop instead of forcing a map load.
        const int steps = group.interest >= 75 ? 4 : group.interest >= 35 ? 2 : 1;
        for( int step = 0; step < steps; ++step ) {
            const point_abs_sm pos = group.abs_pos.xy();
            const point_rel_sm delta = group.target - pos;
            const int dist = std::abs( delta.x() ) + std::abs( delta.y() );
            // Off-screen sieges hold outside the target. Active bubble entry
            // transfers ownership to vanilla, never rolls abstract NPC casualties.
            if( dist <= ( siege ? 4 : 0 ) ||
                rl_dist( pos, player_sm ) <= MAPSIZE * 2 ) {
                break;
            }
            const point_rel_sm dx( delta.x() > 0 ? 1 : -1, 0 );
            const point_rel_sm dy( 0, delta.y() > 0 ? 1 : -1 );
            const std::array<point_rel_sm, 2> choices = std::abs( delta.x() ) >= std::abs( delta.y() ) ?
                    std::array<point_rel_sm, 2>{ dx, dy } : std::array<point_rel_sm, 2>{ dy, dx };
            bool advanced = false;
            for( const point_rel_sm &dir : choices ) {
                if( ( dir.x() != 0 && delta.x() == 0 ) || ( dir.y() != 0 && delta.y() == 0 ) ) {
                    continue;
                }
                const point_abs_sm next = pos + dir;
                const auto dest = overmaps.find( project_to<coords::om>( next ) );
                if( dest == overmaps.end() ) {
                    continue;
                }
                const point_om_omt omt = project_remain<coords::om>( project_to<coords::omt>( next ) ).remainder;
                const oter_id terrain = dest->second->ter( { omt, 0 } );
                if( is_water_body( terrain ) || terrain->get_travel_cost_type() == oter_travel_cost_type::water ) {
                    continue;
                }
                group.abs_pos = tripoint_abs_sm( next, 0 );
                advanced = true;
                break;
            }
            if( !advanced ) {
                break;
            }
        }
        // A genuinely present, overwhelming horde can scatter an independent
        // shelter. NPCs walk away through the normal scheduler; nobody is erased.
        if( siege && rl_dist( group.abs_pos.xy(), group.target ) <= 4 &&
            rl_dist( group.abs_pos.xy(), player_sm ) > MAPSIZE * 2 ) {
            const tripoint_abs_omt center( project_to<coords::omt>( group.target ), 0 );
            auto shelter = immersion_settlements.find( center );
            if( shelter != immersion_settlements.end() && shelter->second.kind == 1 &&
                group.immersion_member_count() > 0 ) {
                shelter->second.siege_near_until = now + 6_hours;
            }
            if( shelter != immersion_settlements.end() && shelter->second.kind == 1 &&
                group.immersion_member_count() >= static_cast<size_t>(
                    std::max( 3, shelter->second.residents * 2 + shelter->second.defenses ) ) ) {
                immersion_settlement &r = shelter->second;
                const bool valid = r.evacuate_until > now && r.evacuation_target != center &&
                    immersion_valid_escape( r.evacuation_target );
                if( !valid ) {
                    const auto escape = immersion_choose_escape( center,
                        project_to<coords::omt>( group.abs_pos ), player );
                    if( escape ) {
                        r.evacuation_target = *escape;
                        r.evacuate_until = now + 3_days;
                        immersion_note_community_change( center );
                    } else {
                        // There is a real threat, but no proven escape route.
                        // Never manufacture a destination across water/map edges.
                        r.evacuate_until = calendar::turn_zero;
                    }
                }
                r.pressure = 100;
            }
        }
        // Node transfer preserves the exact group, concrete monsters and budget.
        // No copy/population reconstruction, and no neighbouring map generation.
        const auto destination = overmaps.find( project_to<coords::om>( group.abs_pos.xy() ) );
        if( destination != overmaps.end() &&
            ( destination->second.get() != &om || current->first != group.rel_pos() ) ) {
            --immersion_group_offset[*region];
            auto node = om.zg.extract( current );
            node.key() = node.mapped().rel_pos();
            destination->second->zg.insert( std::move( node ) );
        }
    }
    if( it == om.zg.end() ) {
        immersion_group_cursor.erase( *region );
        immersion_group_offset.erase( *region );
    }
}
