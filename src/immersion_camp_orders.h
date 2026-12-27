#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_ORDERS_H
#define CATA_SRC_IMMERSION_CAMP_ORDERS_H

#include "activity_actor_definitions.h"
#include "activity_handlers.h"
#include "basecamp.h"
#include "craft_command.h"
#include "crafting_gui.h"
#include "itype.h"
#include "immersion_camp_schedule.h"
#include "inventory.h"
#include "item_location.h"
#include "map.h"
#include "mapdata.h"
#include "npc.h"
#include "overmapbuffer.h"
#include "recipe.h"

namespace immersion_camp
{
// Only ordinary solid-result recipes can be run without an interactive prompt.
inline bool order_recipe_supported( const recipe &rec )
{
    std::string why;
    return !rec.is_nested() && !rec.is_practice() && !rec.is_blacklisted() &&
           !rec.category->is_building && !rec.result().is_null() &&
           rec.result()->phase == phase_id::SOLID && !rec.has_byproducts() &&
           rec.result_eocs.empty() && rec.npc_can_craft( why );
}

inline recipe_id order_recipe( const npc &worker )
{
    const diag_value *value = worker.maybe_get_value( "imm_camp_order_recipe" );
    return value && value->is_str() ? recipe_id( value->str() ) : recipe_id::NULL_ID();
}

// Small bounded per-resident FIFO, using existing serialized NPC variables.
// Orders share the chosen workbench; moving an order never consumes resources.
struct queued_order {
    recipe_id recipe;
    int mode = 0;
    int count = 0;
};
inline std::string queue_key( int index, const char *field )
{
    return "imm_camp_queue_" + std::to_string( index ) + "_" + field;
}
inline std::vector<queued_order> local_queue( const npc &worker )
{
    std::vector<queued_order> result;
    const int size = work_setting( worker, "imm_camp_queue_size", 0, 8 );
    for( int i = 0; i < size; ++i ) {
        const diag_value *v = worker.maybe_get_value( queue_key( i, "recipe" ) );
        const int mode = work_setting( worker, queue_key( i, "mode" ).c_str(), 0, 3 );
        const int count = work_setting( worker, queue_key( i, "count" ).c_str(), 0, 1000000 );
        if( v && v->is_str() && mode && count ) {
            result.push_back( { recipe_id( v->str() ), mode, count } );
        }
    }
    return result;
}
inline void save_local_queue( npc &worker, const std::vector<queued_order> &orders )
{
    const int size = std::min( 8, static_cast<int>( orders.size() ) );
    for( int i = 0; i < size; ++i ) {
        worker.set_value( queue_key( i, "recipe" ), orders[i].recipe.str() );
        worker.set_value( queue_key( i, "mode" ), orders[i].mode );
        worker.set_value( queue_key( i, "count" ), orders[i].count );
    }
    worker.set_value( "imm_camp_queue_size", size );
}
inline bool promote_local_order( npc &worker )
{
    if( work_setting( worker, "imm_camp_order_mode", 0, 3 ) ||
        work_setting( worker, "imm_camp_order_pending", 0, 1 ) ||
        work_setting( worker, "imm_camp_order_paused", 0, 1 ) ) {
        return false;
    }
    auto orders = local_queue( worker );
    if( orders.empty() ) {
        return false;
    }
    const auto &next = orders.front();
    if( !next.recipe.is_valid() || !order_recipe_supported( *next.recipe ) ) {
        return false; // Keep invalid queue entry visible and let the player remove it.
    }
    const int generation = work_setting( worker, "imm_camp_order_generation", 0, 1000000 );
    worker.set_value( "imm_camp_order_generation", generation % 1000000 + 1 );
    worker.set_value( "imm_camp_order_recipe", next.recipe.str() );
    worker.set_value( "imm_camp_order_mode", next.mode );
    worker.set_value( "imm_camp_order_count", next.count );
    worker.set_value( "imm_camp_order_completed", 0 );
    orders.erase( orders.begin() );
    save_local_queue( worker, orders );
    return true;
}

inline bool order_station_valid( basecamp &camp, const tripoint_bub_ms &station )
{
    map &here = get_map();
    return here.inbounds( station ) &&
           camp.point_within_camp( coords::project_to<coords::omt>( here.get_abs( station ) ) ) &&
           here.furn( station ).obj().workbench && !here.veh_at( station ) &&
           !here.dangerous_field_at( station );
}

// Start one native craft, or resume a matching unfinished one. No remote simulation.
inline bool start_local_order( npc &worker )
{
    promote_local_order( worker );
    const int mode = work_setting( worker, "imm_camp_order_mode", 0, 3 );
    const int target = work_setting( worker, "imm_camp_order_count", 0, 1000000 );
    const int generation = work_setting( worker, "imm_camp_order_generation", 0, 1000000 );
    const recipe_id id = order_recipe( worker );
    const diag_value *pos = worker.maybe_get_value( "imm_camp_order_station" );
    if( work_setting( worker, "imm_camp_order_paused", 0, 1 ) ||
        mode == 0 || ( mode != 3 && target == 0 ) || generation == 0 ||
        !id.is_valid() || !order_recipe_supported( *id ) || !pos || !pos->is_tripoint() ||
        !worker.assigned_camp || worker.has_companion_mission() || worker.has_destination() ||
        worker.has_player_activity() ) {
        return false;
    }
    const auto camp = overmap_buffer.find_camp( worker.assigned_camp->xy() );
    map &here = get_map();
    const auto station = here.get_bub( pos->tripoint() );
    if( !camp || station.z() != worker.posz() || !order_station_valid( **camp, station ) ) {
        return false;
    }
    if( square_dist( station, worker.pos_bub() ) > 1 ) {
        const auto route = route_adjacent( worker, station );
        if( route.empty() ) {
            return false;
        }
        const activity_id travel( "ACT_MULTIPLE_CRAFT" );
        worker.assign_activity( travel );
        player_activity arrival( travel );
        arrival.placement = here.get_abs( station );
        worker.set_destination( route, arrival );
        return true;
    }
    if( item_location unfinished = worker.get_item_to_craft() ) {
        if( unfinished->is_craft() && unfinished->get_making().ident() == id &&
            unfinished->get_var( "imm_camp_order_generation", 0.0 ) == generation &&
            unfinished->get_var( "imm_camp_order_worker", -1.0 ) == worker.getID().get_value() &&
            worker.can_continue_craft( *unfinished ) ) {
            worker.assign_activity( player_activity( craft_activity_actor( unfinished, false ) ) );
            return true;
        }
        return false;
    }
    // If an interrupted in-progress craft is no longer reachable, don't spend more inputs.
    if( work_setting( worker, "imm_camp_order_pending", 0, 1 ) != 0 ) {
        return false;
    }
    if( mode == 2 ) {
        const inventory &inv = worker.crafting_inventory();
        const int stock = id->result()->count_by_charges() ? inv.charges_of( id->result(), target ) :
                          inv.amount_of( id->result(), false, target );
        if( stock >= target ) {
            return false;
        }
    }
    craft_command command( &*id, 1, false, &worker, station );
    if( !command.execute_automatic( generation ) ) {
        return false;
    }
    worker.set_value( "imm_camp_order_pending", 1 );
    return true;
}

inline void record_order_completion( npc &worker, const item &craft )
{
    const int mode = work_setting( worker, "imm_camp_order_mode", 0, 3 );
    const int generation = work_setting( worker, "imm_camp_order_generation", 0, 1000000 );
    if( !craft.is_craft() || !generation ||
        craft.get_var( "imm_camp_order_worker", -1.0 ) != worker.getID().get_value() ||
        craft.get_var( "imm_camp_order_generation", 0.0 ) != generation ||
        craft.get_making().ident() != order_recipe( worker ) ) {
        return;
    }
    worker.set_value( "imm_camp_order_pending", 0 );
    worker.set_value( "imm_camp_order_completed", std::min( 1000000,
                      work_setting( worker, "imm_camp_order_completed", 0, 1000000 ) + 1 ) );
    if( mode == 1 ) {
        const int remaining = std::max( 0, work_setting( worker, "imm_camp_order_count", 0, 1000000 ) - 1 );
        worker.set_value( "imm_camp_order_count", remaining );
        if( remaining == 0 ) {
            worker.set_value( "imm_camp_order_mode", 0 );
        }
    }
}
} // namespace immersion_camp
#endif
