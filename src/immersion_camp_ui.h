#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_UI_H
#define CATA_SRC_IMMERSION_CAMP_UI_H

#include <array>
#include <climits>
#include <map>
#include <tuple>
#include <string>
#include <set>
#include <vector>

#include "basecamp.h"
#include "calendar.h"
#include "clzones.h"
#include "construction.h"
#include "construction_category.h"
#include "construction_group.h"
#include "game.h"
#include "faction.h"
#include "immersion_ui.h"
#include "immersion_npc_ui.h"
#include "immersion_camp_schedule.h"
#include "immersion_camp_orders.h"
#include "immersion_camp_map.h"
#include "bodypart.h"
#include "recipe_dictionary.h"
#include "input_context.h"
#include "map.h"
#include "item.h"
#include "line.h"
#include "mapdata.h"
#include "memory_fast.h"
#include "messages.h"
#include "npc.h"
#include "output.h"
#include "player_activity.h"
#include "requirements.h"
#include "skill.h"
#include "ui_manager.h"
#include "vpart_position.h"

namespace immersion_camp
{
// This view deliberately uses existing camp members, saved job priorities and zones.
// Only native activities perform construction or consume resources.
enum class action { none, close, vanilla, zones, assign, inspect, erase, craft, craft_at, order, cancel_order, zone_rename, zone_resize, zone_remove };

struct session {
    std::array<char, 128> search{};
    int tab = 0;
    int category = 0;
    int selection = -1;
    int resident = 0;
    int placement_mode = 0;
    planner_state planner;
    int zone_selection = -1;
    int zone_template = 0;
    bool resize_on_map = false;
    bool bulk = false;
    bool matrix = false;
    std::vector<recipe_id> recipes;
    int recipe_worker = -1;
    std::string filtered_recipe_search;
    std::vector<recipe_id> filtered_recipes;
    std::array<char, 128> recipe_search{};
    recipe_id production_recipe;
    int order_mode = 0;
    int order_count = 5;
    action next = action::none;
};

class camp_window : public immersion_studio::window
{
    basecamp &camp;
    session &state;
    std::vector<npc_ptr> residents;
    std::vector<construction_category_id> categories;
    std::map<construction_category_id, std::map<construction_group_str_id, std::vector<int>>> catalog;
    std::string catalog_search = "\n";

    cataimgui::bounds get_bounds() override {
        if( studio().numbers.count( "width" ) || studio().numbers.count( "height" ) ) {
            return studio_bounds( 91, 86 );
        }
        const ImVec2 screen = ImGui::GetMainViewport()->Size;
        return { screen.x * .045f, screen.y * .06f, screen.x * .91f, screen.y * .86f };
    }

    void command( const char *label, action a ) {
        if( ImGui::Button( label ) ) {
            state.next = a;
        }
    }

    void overview() {
        ImGui::Text( _( "Residents: %d" ), static_cast<int>( residents.size() ) );
        const faction *owner = g->faction_manager_ptr->get( camp.get_owner() );
        if( owner ) {
            ImGui::Text( _( "Food supply: %d kcal" ), owner->food_supply().kcal() );
        }
        ImGui::Text( _( "Water supply: %s" ), camp.has_water() ? _( "Available" ) : _( "Unavailable" ) );
        int working = 0;
        for( const npc_ptr &n : residents ) {
            if( n && ( n->has_player_activity() || n->has_companion_mission() ) ) {
                ++working;
            }
        }
        ImGui::Text( _( "Residents working or on missions: %d" ), working );
        ImGui::Text( _( "Residents available / idle: %d" ), static_cast<int>( residents.size() ) - working );
        if( owner && !residents.empty() ) {
            ImGui::Text( _( "Estimated food days at 2500 kcal/person: %.1f" ),
                         owner->food_supply().kcal() / ( 2500.0 * residents.size() ) );
        }
        long long blueprint_tiles = 0;
        for( const auto &ref : zone_manager::get_manager().get_zones( camp.get_owner() ) ) {
            const auto &z = ref.get();
            if( z.get_enabled() && z.get_type() == zone_type_id( "CONSTRUCTION_BLUEPRINT" ) ) {
                const auto a = z.get_start_point();
                const auto b = z.get_end_point();
                blueprint_tiles += static_cast<long long>( b.x() - a.x() + 1 ) *
                                   ( b.y() - a.y() + 1 ) * ( b.z() - a.z() + 1 );
            }
        }
        ImGui::Text( _( "Enabled blueprint zone tiles (including completed tiles): %lld" ), blueprint_tiles );
        ImGui::Separator();
        for( const auto &n : residents ) {
            if( n ) {
                const auto id = order_recipe( *n );
                const std::string status = n->has_companion_mission() ? _( "Camp mission" ) :
                                           n->has_player_activity() ? n->activity.get_verb().translated() :
                                           n->has_destination() ? _( "Traveling" ) : _( "Idle" );
                ImGui::Text( "%s — %s", n->disp_name().c_str(), status.c_str() );
                if( id.is_valid() && work_setting( *n, "imm_camp_order_mode", 0, 3 ) ) {
                    ImGui::TextDisabled( "%s: %s", _( "Production" ), id->result_name().c_str() );
                }
            }
        }
        ImGui::Separator();
        command( _( "Native camp missions" ), action::vanilla );
    }

    immersion_life::reserves observed_storage;
    std::array<int, immersion_community::facility_count> observed_facilities{};
    bool has_logistics_scan = false;
    bool partial_logistics_scan = false;
    // Bounded, explicit read of existing loaded camp zones. Never load the
    // remote camp's maps, count overlapping zones twice or fabricate supplies.
    void refresh_logistics() {
        observed_storage = {};
        observed_facilities.fill( 0 );
        partial_logistics_scan = false;
        has_logistics_scan = true;
        map &here = get_map();
        std::set<tripoint_abs_ms> seen_storage;
        std::set<tripoint_abs_ms> seen_facilities;
        int checked = 0;
        for( const auto &ref : zone_manager::get_manager().get_zones( camp.get_owner() ) ) {
            const auto &zone = ref.get();
            const std::string type = zone.get_type().str();
            if( !zone.get_enabled() || ( type != "CAMP_STORAGE" && type.rfind( "LOOT_", 0 ) != 0 ) ) {
                continue;
            }
            const auto lo = zone.get_start_point();
            const auto hi = zone.get_end_point();
            for( int z = lo.z(); z <= hi.z() && checked < 4096; ++z ) {
                for( int y = lo.y(); y <= hi.y() && checked < 4096; ++y ) {
                    for( int x = lo.x(); x <= hi.x() && checked < 4096; ++x ) {
                        ++checked;
                        const tripoint_abs_ms abs( x, y, z );
                        if( !here.inbounds( abs ) || !planning_area( camp, abs ) ) {
                            partial_logistics_scan = true;
                            continue;
                        }
                        if( !seen_storage.insert( abs ).second ) { continue; }
                        const auto p = here.get_bub( abs );
                        if( here.has_flag( ter_furn_flag::TFLAG_SEALED, p ) ) {
                            partial_logistics_scan = true;
                            continue;
                        }
                        for( const item &it : here.i_at( p ) ) {
                            if( it.mission_id >= 0 || it.active || !it.get_old_owner().is_null() ||
                                ( !it.get_owner().is_null() && it.get_owner() != camp.get_owner() ) ) {
                                continue;
                            }
                            using immersion_life::need;
                            const int n = immersion_life::item_portions( it );
                            observed_storage.food += immersion_life::matches( need::food, it ) ? n : 0;
                            if( immersion_life::transferable_drink( it, it.get_owner() ) ) {
                                observed_storage.water += immersion_life::item_portions( *it.all_items_top().front() );
                            } else if( immersion_life::drink_candidate( it ) ) {
                                observed_storage.water += n;
                            }
                            observed_storage.medicine += immersion_life::matches( need::medicine, it ) ? n : 0;
                            observed_storage.tools += immersion_life::matches( need::tools, it ) ? 1 : 0;
                            observed_storage.materials += immersion_life::matches( need::materials, it ) ? n : 0;
                        }
                    }
                }
            }
        }
        partial_logistics_scan = partial_logistics_scan || checked >= 4096;
        int inspected = 0;
        for( const npc_ptr &n : residents ) {
            if( !n || !n->is_active() ) { partial_logistics_scan = true; continue; }
            for( const tripoint_bub_ms &p : here.points_in_radius( n->pos_bub(), 4 ) ) {
                if( ++inspected > 2048 ) { partial_logistics_scan = true; break; }
                if( !here.inbounds( p ) || !here.has_furn( p ) ||
                    !planning_area( camp, here.get_abs( p ) ) ||
                    !seen_facilities.insert( here.get_abs( p ) ).second ) { continue; }
                auto facility = immersion_community::classify( here.furn( p ).id().str(),
                    static_cast<bool>( here.furn( p ).obj().workbench ),
                    here.has_flag_furn( ter_furn_flag::TFLAG_CAN_SIT, p ) );
                if( facility == immersion_community::facility::none &&
                    here.has_flag_furn( ter_furn_flag::TFLAG_CONTAINER, p ) ) {
                    facility = immersion_community::facility::storage;
                }
                if( facility != immersion_community::facility::none ) {
                    ++observed_facilities[static_cast<std::size_t>( facility )];
                }
            }
            if( inspected > 2048 ) { break; }
        }
    }

    void logistics_panel() {
        if( !has_logistics_scan || ImGui::Button( _( "Refresh local observations" ) ) ) {
            refresh_logistics();
        }
        if( partial_logistics_scan ) {
            ImGui::TextWrapped( "%s", _( "Partial observation: some zones or facilities are unloaded, sealed, or beyond the scan budget." ) );
        }
        ImGui::TextUnformatted( _( "Supplies in loaded camp zones" ) );
        for( const auto &d : immersion_community::demands( observed_storage,
                static_cast<int>( residents.size() ) ) ) {
            ImGui::Text( "%s: %d", immersion_humanity::shortage_name( d.resource ), d.available );
        }
        const faction *owner = g->faction_manager_ptr->get( camp.get_owner() );
        if( owner ) {
            ImGui::Text( _( "Separate faction food reserve: %d kcal" ), owner->food_supply().kcal() );
        }
        ImGui::Text( _( "Native camp water: %s" ), camp.has_water() ? _( "Available" ) : _( "Unavailable" ) );
        ImGui::Separator();
        using immersion_community::facility;
        const std::pair<facility, const char *> rows[] = {
            { facility::kitchen, _( "Kitchen fixtures" ) }, { facility::workshop, _( "Workbenches" ) },
            { facility::library, _( "Bookcases" ) }, { facility::water, _( "Water fixtures" ) },
            { facility::medical, _( "Medical furniture" ) }, { facility::rest, _( "Seating" ) },
            { facility::sleeping, _( "Beds" ) }, { facility::storage, _( "Storage furniture" ) }
        };
        for( const auto &row : rows ) {
            ImGui::Text( "%s: %d", row.second, observed_facilities[static_cast<std::size_t>( row.first )] );
        }
        ImGui::Separator();
        // These open the real existing zone, priority and production controls;
        // no UI shortcut performs a physical action or bypasses camp ownership.
        if( ImGui::Button( _( "Manage zones" ) ) ) { state.tab = 3; }
        ImGui::SameLine();
        if( ImGui::Button( _( "Assign and prioritize work" ) ) ) { state.tab = 4; }
        ImGui::SameLine();
        if( ImGui::Button( _( "Production orders" ) ) ) { state.tab = 6; }
    }

    static const char *job_help( const activity_id &id ) {
        const std::map<std::string, const char *> help = {
            { "ACT_MULTIPLE_BUTCHER", translate_marker( "Designate a corpse zone; provide suitable butchering tools." ) },
            { "ACT_MULTIPLE_CONSTRUCTION", translate_marker( "Place blueprints in Architect; supply materials and tools in camp storage." ) },
            { "ACT_VEHICLE_REPAIR", translate_marker( "Mark a vehicle repair zone and provide appropriate tools and parts." ) },
            { "ACT_VEHICLE_DECONSTRUCTION", translate_marker( "Mark a vehicle deconstruction zone; provide removal tools." ) },
            { "ACT_MULTIPLE_FARM", translate_marker( "Set up a farm plot with seed choices, seeds and digging tools." ) },
            { "ACT_MULTIPLE_CHOP_TREES", translate_marker( "Mark a chop trees zone and provide an axe or suitable cutting tool." ) },
            { "ACT_MULTIPLE_CHOP_PLANKS", translate_marker( "Put logs in a wood zone and supply a suitable plank-cutting tool." ) },
            { "ACT_MULTIPLE_FISH", translate_marker( "Mark a fishing spot near fishable water and provide fishing equipment." ) },
            { "ACT_MOVE_LOOT", translate_marker( "Create unsorted loot and destination loot zones; put items in the source." ) },
            { "ACT_TIDY_UP", translate_marker( "Create an unsorted loot zone for items left behind by jobs." ) },
            { "ACT_MULTIPLE_DIS", translate_marker( "Mark a disassembly zone, place items and supply disassembly tools." ) }
        };
        auto it = help.find( id.str() );
        return it == help.end() ? _( "Uses native job requirements." ) : _( it->second );
    }

    void resident_list( bool priorities, bool schedule = false, bool production = false ) {
        if( residents.empty() ) {
            ImGui::TextUnformatted( _( "No assigned residents." ) );
            command( _( "Assign residents" ), action::assign );
            return;
        }
        if( priorities || schedule ) {
            ImGui::Checkbox( _( "Apply changes to all residents" ), &state.bulk );
        }
        if( priorities ) {
            ImGui::SameLine();
            ImGui::Checkbox( _( "Priority matrix" ), &state.matrix );
            if( state.matrix && residents.front() ) {
                auto jobs = residents.front()->job.get_prioritised_vector();
                std::sort( jobs.begin(), jobs.end() );
                if( ImGui::BeginTable( "##priorities", jobs.size() + 1,
                                       ImGuiTableFlags_Borders | ImGuiTableFlags_ScrollX |
                                       ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit ) ) {
                    ImGui::TableSetupColumn( _( "Resident" ), ImGuiTableColumnFlags_WidthFixed, 150 );
                    for( const auto &id : jobs ) {
                        ImGui::TableSetupColumn( player_activity( id ).get_verb().translated().c_str() );
                    }
                    ImGui::TableSetupScrollFreeze( 1, 1 );
                    ImGui::TableHeadersRow();
                    for( const auto &n : residents ) {
                        if( !n ) {
                            continue;
                        }
                        ImGui::PushID( n->getID().get_value() );
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted( n->disp_name().c_str() );
                        for( const auto &id : jobs ) {
                            ImGui::TableNextColumn();
                            ImGui::PushID( id.c_str() );
                            const int v = n->job.get_priority_of_job( id );
                            int priority = v <= 0 ? 0 : 6 - std::min( 5, v );
                            ImGui::SetNextItemWidth( 85 );
                            if( ImGui::SliderInt( "##priority", &priority, 0, 5 ) ) {
                                n->job.set_task_priority( id, priority == 0 ? 0 : 6 - priority );
                                if( state.bulk ) {
                                    for( const auto &other : residents ) {
                                        if( other ) {
                                            other->job.set_task_priority( id, priority == 0 ? 0 : 6 - priority );
                                        }
                                    }
                                }
                            }
                            if( ImGui::IsItemHovered() ) {
                                ImGui::SetTooltip( "%s", job_help( id ) );
                            }
                            ImGui::PopID();
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
                return;
            }
        }
        state.resident = std::clamp( state.resident, 0, static_cast<int>( residents.size() ) - 1 );
        if( ImGui::BeginTable( "residents", 2, ImGuiTableFlags_Resizable |
                               ImGuiTableFlags_BordersInnerV ) ) {
            ImGui::TableNextColumn();
            ImGui::BeginChild( "resident_list" );
            for( size_t i = 0; i < residents.size(); ++i ) {
                ImGui::PushID( static_cast<int>( i ) );
                if( residents[i] && ImGui::Selectable( residents[i]->disp_name().c_str(),
                                                      state.resident == static_cast<int>( i ) ) ) {
                    state.resident = i;
                    state.production_recipe = recipe_id::NULL_ID();
                }
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::TableNextColumn();
            ImGui::BeginChild( "resident_details" );
            const npc_ptr &n = residents[state.resident];
            if( n ) {
                ImGui::TextUnformatted( n->disp_name().c_str() );
                ImGui::Text( _( "Health: %d / %d" ), n->get_hp(), n->get_hp_max() );
                ImGui::Text( _( "Hunger: %d   Thirst: %d   Sleepiness: %d" ),
                             n->get_hunger(), n->get_thirst(), n->get_sleepiness() );
                const std::string current = n->has_companion_mission() ? _( "Camp mission" ) :
                                            n->has_player_activity() ? n->activity.get_verb().translated() :
                                            n->has_destination() ? _( "Traveling" ) : _( "Idle" );
                ImGui::TextWrapped( "%s", current.c_str() );
                const auto setting = [&]( const std::string &key, int value ) {
                    n->set_value( key, value );
                    if( state.bulk ) {
                        for( const auto &other : residents ) {
                            if( other ) {
                                other->set_value( key, value );
                            }
                        }
                    }
                };
                if( !priorities && !schedule && !production ) {
                    for( const bodypart_id &bp : n->get_all_body_parts( get_body_part_flags::only_main ) ) {
                        const int max_hp = n->get_part_hp_max( bp );
                        const int hp = n->get_part_hp_cur( bp );
                        const int bars = max_hp > 0 ? std::clamp( ( hp * 5 + max_hp - 1 ) / max_hp, 0, 5 ) : 0;
                        ImGui::Text( "%-14s %d/%d", body_part_name( bp ).c_str(), hp, max_hp );
                        ImGui::SameLine();
                        ImGui::TextColored( ImVec4( bars >= 4 ? .35f : .9f, bars >= 3 ? .85f : .25f, .18f, 1 ),
                                            "%s", ( std::string( bars, '|' ) + std::string( 5 - bars, '.' ) ).c_str() );
                    }
                }
                if( production ) {
                    ImGui::Separator();
                    const bool ready = n->is_active() && !n->has_companion_mission() &&
                                       !n->has_player_activity() && !n->has_destination();
                    ImGui::BeginDisabled( !ready );
                    command( _( "Assign craft" ), action::craft );
                    command( _( "Assign craft at nearby workbench" ), action::craft_at );
                    ImGui::EndDisabled();
                    ImGui::TextWrapped( "%s", _( "Manual crafting uses native recipe and component selection." ) );
                    ImGui::Separator();
                    const int mode = work_setting( *n, "imm_camp_order_mode", 0, 3 );
                    const recipe_id active = order_recipe( *n );
                    if( mode && active.is_valid() ) {
                        ImGui::TextWrapped( "%s: %s", _( "Current order" ), active->result_name().c_str() );
                        ImGui::Text( _( "Quantity / target: %d" ), work_setting( *n, "imm_camp_order_count", 0, 1000000 ) );
                        if( work_setting( *n, "imm_camp_order_pending", 0, 1 ) ) {
                            ImGui::TextUnformatted( _( "In-progress craft outstanding" ) );
                        }
                        ImGui::Text( _( "Completed batches: %d" ), work_setting( *n, "imm_camp_order_completed", 0, 1000000 ) );
                        bool paused = work_setting( *n, "imm_camp_order_paused", 0, 1 ) != 0;
                        if( ImGui::Checkbox( _( "Pause future batches" ), &paused ) ) {
                            n->set_value( "imm_camp_order_paused", paused ? 1 : 0 );
                        }
                        command( _( "Stop current order / advance queue" ), action::cancel_order );
                    }
                    if( !mode && work_setting( *n, "imm_camp_order_pending", 0, 1 ) ) {
                        ImGui::TextWrapped( "%s", _( "An unfinished craft is still reserved. Finish it before the queue advances, or explicitly replace the order." ) );
                    }
                    auto queue = local_queue( *n );
                    ImGui::Separator();
                    ImGui::Text( _( "Queued orders: %d / 8" ), static_cast<int>( queue.size() ) );
                    int move_up = -1;
                    int remove = -1;
                    for( size_t i = 0; i < queue.size(); ++i ) {
                        ImGui::PushID( static_cast<int>( i ) );
                        const auto &entry = queue[i];
                        ImGui::TextWrapped( "%s — %s %d", entry.recipe.is_valid() ?
                                            entry.recipe->result_name().c_str() : entry.recipe.str().c_str(),
                                            entry.mode == 1 ? _( "Batches" ) :
                                            entry.mode == 2 ? _( "Stock target" ) : _( "Forever" ), entry.count );
                        if( i > 0 && ImGui::SmallButton( _( "Move up" ) ) ) {
                            move_up = i;
                        }
                        ImGui::SameLine();
                        if( ImGui::SmallButton( _( "Remove" ) ) ) {
                            remove = i;
                        }
                        ImGui::PopID();
                    }
                    if( remove >= 0 ) {
                        queue.erase( queue.begin() + remove );
                        save_local_queue( *n, queue );
                    } else if( move_up > 0 ) {
                        std::swap( queue[move_up], queue[move_up - 1] );
                        save_local_queue( *n, queue );
                    }
                    if( !queue.empty() && !mode ) {
                        bool paused = work_setting( *n, "imm_camp_order_paused", 0, 1 ) != 0;
                        if( ImGui::Checkbox( _( "Pause queue" ), &paused ) ) {
                            n->set_value( "imm_camp_order_paused", paused ? 1 : 0 );
                        }
                    }
                    ImGui::TextWrapped( "%s", _( "Queued recipes use this resident's existing workbench. Stock/forever orders require stopping the current order to advance." ) );
                    ImGui::InputTextWithHint( "##recipe_search", _( "Search known recipes..." ),
                                              state.recipe_search.data(), state.recipe_search.size() );
                    if( state.recipe_worker != n->getID().get_value() ||
                        ImGui::Button( _( "Refresh known recipes" ) ) ) {
                        state.recipe_worker = n->getID().get_value();
                        state.recipes.clear();
                        for( const recipe *r : n->get_group_available_recipes() ) {
                            if( order_recipe_supported( *r ) ) {
                                state.recipes.push_back( r->ident() );
                            }
                        }
                        std::sort( state.recipes.begin(), state.recipes.end(), []( const recipe_id &a, const recipe_id &b ) {
                            return a->result_name() < b->result_name();
                        } );
                        state.filtered_recipe_search = "\n";
                    }
                    if( state.filtered_recipe_search != state.recipe_search.data() ) {
                        state.filtered_recipe_search = state.recipe_search.data();
                        state.filtered_recipes.clear();
                        for( const auto &id : state.recipes ) {
                            if( lcmatch( id->result_name(), state.filtered_recipe_search ) ) {
                                state.filtered_recipes.push_back( id );
                            }
                        }
                    }
                    ImGui::Text( _( "Matching supported recipes: %d" ), static_cast<int>( state.filtered_recipes.size() ) );
                    if( ImGui::BeginChild( "##recipe_results", ImVec2( 0, 180 ), ImGuiChildFlags_Borders ) ) {
                        ImGuiListClipper clipper;
                        clipper.Begin( state.filtered_recipes.size() );
                        while( clipper.Step() ) {
                            for( int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i ) {
                                const auto &id = state.filtered_recipes[i];
                                ImGui::PushID( id.c_str() );
                                if( ImGui::Selectable( id->result_name().c_str(), state.production_recipe == id ) ) {
                                    state.production_recipe = id;
                                }
                                ImGui::PopID();
                            }
                        }
                    }
                    ImGui::EndChild();
                    if( state.production_recipe.is_valid() ) {
                        const recipe &r = *state.production_recipe;
                        ImGui::TextWrapped( "%s", r.result_name().c_str() );
                        cataimgui::draw_colored_text( r.simple_requirements().list_all(), c_light_gray,
                                                      ImGui::GetContentRegionAvail().x );
                    }
                    const char *order_modes[] = { _( "Craft X batches" ), _( "Maintain X nearby stock" ), _( "Repeat forever" ) };
                    ImGui::Combo( _( "Order type" ), &state.order_mode, order_modes, 3 );
                    if( state.order_mode != 2 ) {
                        ImGui::InputInt( _( "Quantity" ), &state.order_count );
                        state.order_count = std::clamp( state.order_count, 1, 1000000 );
                    }
                    ImGui::BeginDisabled( !ready || !state.production_recipe.is_valid() ||
                                          !n->has_recipe( &*state.production_recipe ) );
                    command( _( "Set recurring order at workbench" ), action::order );
                    ImGui::EndDisabled();
                    const diag_value *station = n->maybe_get_value( "imm_camp_order_station" );
                    ImGui::BeginDisabled( queue.size() >= 8 || !station || !station->is_tripoint() ||
                                          !state.production_recipe.is_valid() ||
                                          !n->has_recipe( &*state.production_recipe ) );
                    if( ImGui::Button( _( "Queue at existing workbench" ) ) ) {
                        queue.push_back( { state.production_recipe, state.order_mode + 1, state.order_count } );
                        save_local_queue( *n, queue );
                    }
                    ImGui::EndDisabled();
                    ImGui::TextWrapped( "%s", _( "Requires a loaded safe workbench and reachable supplies. Stops when inputs are missing; only actual completed crafts count." ) );
                } else if( schedule ) {
                    ImGui::Separator();
                    int mode = work_setting( *n, "imm_camp_shift_mode", 0, 2 );
                    int start = work_setting( *n, "imm_camp_shift_start", 8, 23 );
                    int end = work_setting( *n, "imm_camp_shift_end", 17, 23 );
                    const char *modes[] = { _( "Any hour" ), _( "Daily work shift" ), _( "Pause new work" ) };
                    if( ImGui::Combo( _( "Work schedule" ), &mode, modes, 3 ) ) {
                        setting( "imm_camp_shift_mode", mode );
                    }
                    if( mode == 1 ) {
                        if( ImGui::SliderInt( _( "Start hour" ), &start, 0, 23 ) ) {
                            setting( "imm_camp_shift_start", start );
                        }
                        if( ImGui::SliderInt( _( "End hour" ), &end, 0, 23 ) ) {
                            setting( "imm_camp_shift_end", end );
                        }
                    }
                    bool hourly = work_setting( *n, "imm_camp_hourly", 0, 1 ) != 0;
                    if( ImGui::Checkbox( _( "Use individual hourly schedule" ), &hourly ) ) {
                        setting( "imm_camp_hourly", hourly ? 1 : 0 );
                    }
                    bool study = work_setting( *n, "imm_camp_idle_study", 0, 1 ) != 0;
                    if( ImGui::Checkbox( _( "Read skill books during idle time" ), &study ) ) {
                        setting( "imm_camp_idle_study", study ? 1 : 0 );
                    }
                    if( hourly ) {
                        ImGui::TextUnformatted( _( "Click a slot to cycle Free / Work / Study." ) );
                        if( ImGui::Button( _( "Day shift template" ) ) ) {
                            for( int h = 0; h < 24; ++h ) {
                                setting( hourly_key( h ), h >= 8 && h < 17 ? 1 : 0 );
                            }
                        }
                        ImGui::SameLine();
                        if( ImGui::Button( _( "Night shift template" ) ) ) {
                            for( int h = 0; h < 24; ++h ) {
                                setting( hourly_key( h ), h >= 20 || h < 5 ? 1 : 0 );
                            }
                        }
                        for( int h = 0; h < 24; ++h ) {
                            if( h % 4 ) {
                                ImGui::SameLine();
                            }
                            const int slot = hourly_slot( *n, h );
                            const char *names[] = { _( "Free" ), _( "Work" ), _( "Study" ) };
                            ImGui::PushID( h );
                            const std::string label = std::to_string( h ) + ": " + names[slot];
                            if( ImGui::Button( label.c_str(), ImVec2( 100, 0 ) ) ) {
                                setting( hourly_key( h ), ( slot + 1 ) % 3 );
                            }
                            ImGui::PopID();
                        }
                    }
                    ImGui::TextWrapped( "%s", _( "Study uses readable skill books the NPC carries; native needs and safety take precedence." ) );
                    ImGui::TextWrapped( "%s", _( "Shifts govern new autonomous local jobs. Active work, emergency responses, meals and explicit orders retain native behavior." ) );
                } else if( priorities ) {
                    ImGui::Separator();
                    ImGui::TextUnformatted( _( "Work priorities (1 = highest; 0 = disabled)" ) );
                    for( const activity_id &id : n->job.get_prioritised_vector() ) {
                        ImGui::PushID( id.c_str() );
                        const int native = n->job.get_priority_of_job( id );
                        int priority = native <= 0 ? 0 : 6 - std::min( 5, native );
                        ImGui::SetNextItemWidth( 110 );
                        if( ImGui::SliderInt( "##priority", &priority, 0, 5 ) ) {
                            n->job.set_task_priority( id, priority == 0 ? 0 : 6 - priority );
                            if( state.bulk ) {
                                for( const auto &other : residents ) {
                                    if( other ) {
                                        other->job.set_task_priority( id, priority == 0 ? 0 : 6 - priority );
                                    }
                                }
                            }
                        }
                        if( ImGui::IsItemHovered() ) {
                            ImGui::SetTooltip( _( "Native priority: %d" ), native );
                        }
                        ImGui::SameLine();
                        ImGui::TextUnformatted( player_activity( id ).get_verb().translated().c_str() );
                        ImGui::TextWrapped( "%s", job_help( id ) );
                        ImGui::PopID();
                    }
                } else {
                    command( _( "Inspect resident" ), action::inspect );
                    ImGui::SameLine();
                    command( _( "Assign residents" ), action::assign );
                }
            }
            ImGui::EndChild();
            ImGui::EndTable();
        }
    }

    std::string construction_label( const construction &con ) const {
        if( con.post_terrain.empty() ) {
            return con.group->name();
        }
        if( con.post_is_furniture ) {
            const furn_str_id id( con.post_terrain );
            return id.is_valid() ? id.obj().name() : con.group->name();
        }
        const ter_str_id id( con.post_terrain );
        return id.is_valid() ? id.obj().name() : con.group->name();
    }

    void architect() {
        const auto &all = get_constructions();
        const float height = std::max( 120.f, ImGui::GetContentRegionAvail().y - 225.f );
        ImGui::BeginChild( "##architect_catalog", ImVec2( ImGui::GetContentRegionAvail().x * .25f, height ),
                           ImGuiChildFlags_Borders );
        ImGui::SetNextItemWidth( -1 );
        ImGui::InputTextWithHint( "##construction_search", _( "Search construction..." ),
                                  state.search.data(), state.search.size() );
        if( catalog_search != state.search.data() ) {
            catalog_search = state.search.data();
            catalog.clear();
            for( size_t i = 0; i < all.size(); ++i ) {
                const construction &con = all[i];
                if( con.on_display && ( lcmatch( con.group->name(), catalog_search ) ||
                                        lcmatch( construction_label( con ), catalog_search ) ) ) {
                    catalog[con.category][con.group].push_back( i );
                }
            }
        }
        for( const construction_category_id &category : categories ) {
            const auto &groups = catalog[category];
            if( groups.empty() ) {
                continue;
            }
            ImGui::PushID( category.c_str() );
            if( state.search[0] ) {
                ImGui::SetNextItemOpen( true, ImGuiCond_Always );
            }
            if( ImGui::TreeNode( category->name().c_str() ) ) {
                for( const auto &entry : groups ) {
                    const auto &indices = entry.second;
                    ImGui::PushID( entry.first.c_str() );
                    const bool open = indices.size() == 1 || ImGui::TreeNode( entry.first->name().c_str() );
                    if( open ) {
                        for( int i : indices ) {
                            const construction &con = all[i];
                            ImGui::PushID( i );
#ifdef TILES
                            if( closetilecontext && !con.post_terrain.empty() ) {
                                const ImVec2 lo = ImGui::GetCursorScreenPos();
                                const float sz = ImGui::GetTextLineHeight();
                                closetilecontext->draw_planner_tile( con.post_terrain,
                                        con.post_is_furniture ? TILE_CATEGORY::FURNITURE : TILE_CATEGORY::TERRAIN,
                                        *ImGui::GetWindowDrawList(), lo, ImVec2( lo.x + sz, lo.y + sz ),
                                        -1, 0, 0, IM_COL32_WHITE );
                                ImGui::Dummy( ImVec2( sz, sz ) );
                                ImGui::SameLine();
                            }
#endif
                            const std::string label = indices.size() == 1 ? entry.first->name() :
                                                      construction_label( con );
                            if( ImGui::Selectable( label.c_str(), state.selection == i ) ) {
                                state.selection = i;
                                state.planner.clear_draft();
                            }
                            ImGui::PopID();
                        }
                        if( indices.size() != 1 ) {
                            ImGui::TreePop();
                        }
                    }
                    ImGui::PopID();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild( "##architect_map", ImVec2( 0, height ), ImGuiChildFlags_Borders,
                           ImGuiWindowFlags_NoScrollWithMouse );
        const construction *con = state.selection >= 0 && state.selection < static_cast<int>( all.size() ) ?
                                  &all[state.selection] : nullptr;
        const char *modes[] = { _( "Single" ), _( "Line" ), _( "Rectangle outline" ), _( "Fill" ) };
        for( int i = 0; i < 4; ++i ) {
            if( i ) {
                ImGui::SameLine();
            }
            if( ImGui::RadioButton( modes[i], state.placement_mode == i ) ) {
                state.placement_mode = i;
                state.planner.anchor.reset();
                state.planner.clear_draft();
            }
        }
        if( !con ) {
            ImGui::TextUnformatted( _( "Choose a construction from the catalog." ) );
        }
        draw_planner_map( camp, state.planner, static_cast<brush>( state.placement_mode ), true, con );
        ImGui::EndChild();
        if( con ) {
            const int count = std::max( 1, static_cast<int>( state.planner.pending.size() ) );
            const time_duration duration = time_duration::from_moves( static_cast<int>(
                                               std::min<long long>( INT_MAX, static_cast<long long>( con->time ) * count ) ) );
            ImGui::Text( _( "%s — %d planned tiles | Base labor: %s" ), con->group->name().c_str(),
                         static_cast<int>( state.planner.pending.size() ), to_string( duration ).c_str() );
            ImGui::Text( _( "Estimated food: %d kcal" ), camp.time_to_food( duration, con->activity_level ) );
            ImGui::SameLine();
            ImGui::BeginDisabled( state.planner.pending.empty() );
            if( ImGui::Button( _( "Confirm blueprint" ) ) ) {
                commit_plan( camp, state.planner, *con );
            }
            ImGui::SameLine();
            if( ImGui::Button( _( "Discard draft" ) ) ) {
                state.planner.clear_draft();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            command( _( "Remove blueprint zone" ), action::erase );
            ImGui::BeginDisabled( !state.planner.has_undo );
            if( ImGui::SmallButton( _( "Undo draft" ) ) ) {
                state.planner.redo = std::move( state.planner.pending );
                state.planner.pending = std::move( state.planner.undo );
                state.planner.has_undo = false;
                state.planner.has_redo = true;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled( !state.planner.has_redo );
            if( ImGui::SmallButton( _( "Redo draft" ) ) ) {
                state.planner.undo = std::move( state.planner.pending );
                state.planner.pending = std::move( state.planner.redo );
                state.planner.has_undo = true;
                state.planner.has_redo = false;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled( state.planner.pending.empty() );
            if( ImGui::SmallButton( _( "Copy shape" ) ) ) {
                state.planner.clipboard = state.planner.pending;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled( state.planner.clipboard.empty() );
            if( ImGui::SmallButton( state.planner.paste_armed ? _( "Click map to paste" ) : _( "Paste shape" ) ) ) {
                state.planner.paste_armed = !state.planner.paste_armed;
            }
            ImGui::EndDisabled();
            if( !state.planner.feedback.empty() ) {
                ImGui::TextWrapped( "%s", state.planner.feedback.c_str() );
            }
            ImGui::BeginChild( "##costs", ImVec2( 0, 0 ), ImGuiChildFlags_Borders );
            for( const auto &skill : con->required_skills ) {
                ImGui::Text( "%s: %d", skill.first->name().c_str(), skill.second );
                ImGui::SameLine();
            }
            ImGui::NewLine();
            ImGui::TextWrapped( "%s", con->pre_note.translated().c_str() );
            ImGui::TextDisabled( _( "Requirements per tile / construction stage:" ) );
            cataimgui::draw_colored_text( con->requirements->list_all(), c_light_gray,
                                         ImGui::GetContentRegionAvail().x );
            ImGui::EndChild();
        }
        if( !state.planner.feedback.empty() ) {
            ImGui::TextWrapped( "%s", state.planner.feedback.c_str() );
        }
    }

    void zone_list() {
        auto zones = zone_manager::get_manager().get_zones( camp.get_owner() );
        ImGui::BeginChild( "##zone_catalog", ImVec2( ImGui::GetContentRegionAvail().x * .29f, 0 ),
                           ImGuiChildFlags_Borders );
        command( _( "Native zone editor / add" ), action::zones );
        if( ImGui::Button( _( "Show all types" ) ) ) {
            state.planner.hidden.clear();
            state.planner.show_zones = true;
        }
        std::set<zone_type_id> types;
        for( const auto &ref : zones ) {
            types.insert( ref.get().get_type() );
        }
        for( const zone_type_id &type : types ) {
            ImGui::PushID( type.c_str() );
            bool visible = !state.planner.hidden.count( type );
            const unsigned color = zone_color( type, 255 );
            ImGui::ColorButton( "##zone_color", ImGui::ColorConvertU32ToFloat4( color ),
                                ImGuiColorEditFlags_NoTooltip, ImVec2( 13, 13 ) );
            ImGui::SameLine();
            if( ImGui::Checkbox( type->name().c_str(), &visible ) ) {
                if( visible ) {
                    state.planner.hidden.erase( type );
                } else {
                    state.planner.hidden.insert( type );
                }
            }
            ImGui::PopID();
        }
        ImGui::Separator();
        for( size_t i = 0; i < zones.size(); ++i ) {
            zone_data &zone = zones[i].get();
            ImGui::PushID( static_cast<int>( i ) );
            if( ImGui::Selectable( zone.get_name().c_str(), state.zone_selection == static_cast<int>( i ) ) ) {
                state.zone_selection = i;
                state.resize_on_map = false;
                state.planner.clear_draft();
                state.planner.center = zone.get_center_point();
            }
            ImGui::PopID();
        }
        if( state.zone_selection >= 0 && state.zone_selection < static_cast<int>( zones.size() ) ) {
            zone_data &z = zones[state.zone_selection].get();
            ImGui::Separator();
            ImGui::TextWrapped( "%s", z.get_type()->name().c_str() );
            bool enabled = z.get_enabled();
            ImGui::BeginDisabled( z.get_is_vehicle() || z.get_is_personal() );
            if( ImGui::Checkbox( _( "Enabled for native jobs" ), &enabled ) ) {
                z.set_enabled( enabled );
                zone_manager::get_manager().cache_data();
                zone_manager::get_manager().save_zones();
            }
            command( _( "Rename" ), action::zone_rename );
            if( ImGui::Button( _( "Resize on map" ) ) ) {
                state.zone_template = 0;
                state.resize_on_map = true;
                state.planner.clear_draft();
            }
            command( _( "Native resize" ), action::zone_resize );
            command( _( "Remove" ), action::zone_remove );
            ImGui::EndDisabled();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild( "##zone_map", ImVec2( 0, 0 ), ImGuiChildFlags_Borders,
                           ImGuiWindowFlags_NoScrollWithMouse );
        const std::array<zone_type_id, 5> templates = {{
                zone_type_id( "CAMP_STORAGE" ), zone_type_id( "LOOT_UNSORTED" ),
                zone_type_id( "LOOT_BOOKS" ), zone_type_id( "LOOT_TOOLS" ), zone_type_id( "LOOT_WOOD" )
            }};
        const char *template_names[] = { _( "Inspect only" ), _( "Camp storage" ), _( "Unsorted loot" ),
                                _( "Books" ), _( "Tools" ), _( "Wood" ) };
        ImGui::SetNextItemWidth( 200 );
        if( ImGui::Combo( _( "Zone brush" ), &state.zone_template, template_names, 6 ) ) {
            state.planner.clear_draft();
            state.resize_on_map = false;
        }
        ImGui::SameLine();
        if( state.resize_on_map ) {
            ImGui::TextUnformatted( _( "Draw the new zone rectangle" ) );
            ImGui::SameLine();
            if( ImGui::SmallButton( _( "Cancel resize" ) ) ) {
                state.resize_on_map = false;
                state.planner.clear_draft();
            }
        }
        ImGui::BeginDisabled( ( state.zone_template == 0 && !state.resize_on_map ) ||
                              state.planner.pending.empty() );
        if( ImGui::Button( _( "Confirm zone" ) ) ) {
            if( !state.planner.pending.empty() &&
                std::all_of( state.planner.pending.begin(), state.planner.pending.end(),
            [&]( const auto &p ) { return plan_tile_valid( camp, p, false ); } ) ) {
                auto &mgr = zone_manager::get_manager();
                auto &here = get_map();
                const auto start = here.get_abs( state.planner.pending.front() );
                const auto end = here.get_abs( state.planner.pending.back() );
                bool changed = false;
                if( state.resize_on_map && state.zone_selection >= 0 &&
                    state.zone_selection < static_cast<int>( zones.size() ) ) {
                    zone_data &z = zones[state.zone_selection].get();
                    if( !z.get_is_personal() && !z.get_is_vehicle() &&
                        ( z.get_type() != zone_type_id( "CONSTRUCTION_BLUEPRINT" ) ||
                          std::all_of( state.planner.pending.begin(), state.planner.pending.end(),
                    [&]( const auto &p ) {
                        const auto *other = mgr.get_zone_at( here.get_abs( p ), z.get_type(), camp.get_owner() );
                        return !other || other == &z;
                    } ) ) ) {
                        z.set_position( std::make_pair( start, end ) );
                        mgr.cache_data();
                        changed = true;
                    }
                } else if( state.zone_template > 0 ) {
                    const auto &type = templates[state.zone_template - 1];
                    if( type.is_valid() ) {
                        mgr.add( type->name(), type, camp.get_owner(), false, true, start, end,
                                 nullptr, true );
                        changed = true;
                    }
                }
                if( changed ) {
                    state.planner.feedback = mgr.save_zones() ? _( "Zone saved." ) :
                                             _( "Zone changed in memory; save failed." );
                    state.planner.clear_draft();
                    state.resize_on_map = false;
                } else {
                    state.planner.feedback = _( "Could not change this zone: overlaps or invalid zone type." );
                }
            } else {
                state.planner.feedback = _( "Zone contains unknown, vehicle-occupied or out-of-camp tiles." );
            }
        }
        ImGui::EndDisabled();
        if( !state.planner.feedback.empty() ) {
            ImGui::TextWrapped( "%s", state.planner.feedback.c_str() );
        }
        draw_planner_map( camp, state.planner, brush::fill, state.zone_template != 0 || state.resize_on_map, nullptr, true );
        ImGui::EndChild();
    }

    void draw_controls() override {
        cataimgui::PushMonoFont();
        studio_font();
        const immersion_ui::accent_scope theme;
        ImGui::TextUnformatted( camp.camp_name().c_str() );
        const char *tabs[] = { _( "Overview" ), _( "Residents" ), _( "Architect" ), _( "Zones" ),
                              _( "Work" ), _( "Schedule" ), _( "Production" ) };
        for( int col = 0; col < 7; ++col ) {
            const int i = studio().at( col );
            if( col ) {
                ImGui::SameLine();
            }
            const bool selected = state.tab == i;
            if( selected ) {
                ImGui::PushStyleColor( ImGuiCol_Button, ImGui::GetStyleColorVec4( ImGuiCol_ButtonActive ) );
            }
            if( ImGui::Button( tabs[i] ) ) {
                if( state.tab != i ) {
                    state.planner.clear_draft();
                    state.planner.feedback.clear();
                    state.resize_on_map = false;
                }
                state.tab = i;
            }
            if( selected ) {
                ImGui::PopStyleColor();
            }
        }
        if( ImGui::Button( _( "Logistics" ) ) ) { state.tab = 7; }
        ImGui::SameLine();
        command( _( "Vanilla board (F8)" ), action::vanilla );
        ImGui::SameLine();
        command( _( "Close" ), action::close );
        ImGui::Separator();
        switch( state.tab ) {
            case 0: overview(); break;
            case 1: resident_list( false ); break;
            case 2: architect(); break;
            case 3: zone_list(); break;
            case 4: resident_list( true ); break;
            case 5:
                resident_list( false, true );
                break;
            case 6:
                resident_list( false, false, true );
                break;
            case 7: logistics_panel(); break;
        }
        ImGui::PopFont();
    }

    public:
        camp_window( basecamp &c, session &s ) :
            immersion_studio::window( "camp", "##ImmersionCamp", ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse ), camp( c ), state( s ),
            residents( c.get_npcs_assigned() ) {
            force_to_back = true;
            for( const construction_category &category : construction_categories::get_all() ) {
                categories.push_back( category.id );
            }
        }
};

inline void erase_blueprint( basecamp &camp )
{
    const auto pos = g->look_around();
    if( !pos ) {
        return;
    }
    const tripoint_abs_ms abs = get_map().get_abs( *pos );
    if( !planning_area( camp, abs ) ) {
        return;
    }
    zone_manager &mgr = zone_manager::get_manager();
    for( auto &ref : mgr.get_zones( camp.get_owner() ) ) {
        zone_data &zone = ref.get();
        if( zone.get_type() != zone_type_id( "CONSTRUCTION_BLUEPRINT" ) ) {
            continue;
        }
        const auto lo = zone.get_start_point();
        const auto hi = zone.get_end_point();
        if( abs.z() == lo.z() && abs.x() >= lo.x() && abs.x() <= hi.x() &&
            abs.y() >= lo.y() && abs.y() <= hi.y() &&
            query_yn( _( "Remove entire blueprint zone %s? Existing partial construction will remain." ),
                      zone.get_name() ) ) {
            mgr.remove( zone );
            mgr.cache_data();
            mgr.save_zones();
            return;
        }
    }
}

// Return false to open the original bulletin board after the ImGui window is gone.
inline bool show( basecamp &camp )
{
    static int last_tab = 0;
    session state;
    state.tab = last_tab;
    input_context ctxt( "IMM_CAMP" );
    for( const char *a : { "QUIT", "IMM_VANILLA_MENU", "HELP_KEYBINDINGS", "ANY_INPUT", "MOUSE_MOVE" } ) {
        ctxt.register_action( a );
    }
    ctxt.set_timeout( 16 );
    while( true ) {
        state.next = action::none;
        {
            camp_window window( camp, state );
            while( window.get_is_open() && state.next == action::none ) {
                ui_manager::redraw();
                if( state.next != action::none ) {
                    break;
                }
                const std::string key = ctxt.handle_input();
                if( !ImGui::GetIO().WantTextInput && ctxt.get_raw_input().type != input_event_t::mouse ) {
                    if( key == "QUIT" ) {
                        state.next = action::close;
                    } else if( key == "IMM_VANILLA_MENU" ) {
                        state.next = action::vanilla;
                    }
                }
            }
        }
        last_tab = state.tab;
        switch( state.next ) {
            case action::vanilla: return false;
            case action::close:
            case action::none: return true;
            case action::zones: g->zones_manager(); state.zone_selection = -1; break;
            case action::zone_rename:
            case action::zone_resize:
            case action::zone_remove: {
                zone_manager &mgr = zone_manager::get_manager();
                auto zones = mgr.get_zones( camp.get_owner() );
                if( state.zone_selection < 0 || state.zone_selection >= static_cast<int>( zones.size() ) ) {
                    break;
                }
                zone_data &z = zones[state.zone_selection].get();
                if( state.next == action::zone_rename ) {
                    z.set_name();
                } else if( !z.get_is_personal() && !z.get_is_vehicle() ) {
                    if( state.next == action::zone_remove ) {
                        if( query_yn( _( "Remove zone %s?" ), z.get_name() ) ) {
                            mgr.remove( z );
                            state.zone_selection = -1;
                        }
                    } else {
                        const auto a = g->look_around();
                        const auto b = a ? g->look_around() : a;
                        if( a && b && a->z() == b->z() && get_map().inbounds( *a ) &&
                            get_map().inbounds( *b ) ) {
                            const tripoint_bub_ms lo( std::min( a->x(), b->x() ), std::min( a->y(), b->y() ), a->z() );
                            const tripoint_bub_ms hi( std::max( a->x(), b->x() ), std::max( a->y(), b->y() ), a->z() );
                            if( planning_area( camp, get_map().get_abs( lo ) ) &&
                                planning_area( camp, get_map().get_abs( hi ) ) ) {
                                z.set_position( std::make_pair( get_map().get_abs( lo ), get_map().get_abs( hi ) ) );
                            }
                        }
                    }
                }
                mgr.cache_data();
                mgr.save_zones();
                break;
            }
            case action::assign: camp.worker_assignment_ui(); break;
            case action::inspect: {
                const auto residents = camp.get_npcs_assigned();
                if( state.resident >= 0 && state.resident < static_cast<int>( residents.size() ) &&
                    residents[state.resident] ) {
                    const npc_ptr &who = residents[state.resident];
                    if( immersion_humanity::show_profile( *who, {}, who->is_player_ally() ) ==
                        immersion_humanity::classic_menu ) {
                        who->disp_info();
                    }
                }
                break;
            }
            case action::erase: erase_blueprint( camp ); break;
            case action::cancel_order: {
                const auto residents = camp.get_npcs_assigned();
                if( state.resident >= 0 && state.resident < static_cast<int>( residents.size() ) && residents[state.resident] ) {
                    residents[state.resident]->set_value( "imm_camp_order_mode", 0 );
                }
                break;
            }
            case action::order: {
                const auto residents = camp.get_npcs_assigned();
                if( state.resident < 0 || state.resident >= static_cast<int>( residents.size() ) ) {
                    break;
                }
                const npc_ptr &worker = residents[state.resident];
                if( !worker || !worker->is_active() || worker->has_companion_mission() ||
                    worker->has_player_activity() || worker->has_destination() ||
                    !state.production_recipe.is_valid() || !order_recipe_supported( *state.production_recipe ) ||
                    !worker->has_recipe( &*state.production_recipe ) ) {
                    break;
                }
                const auto station = g->look_around();
                if( !station || station->z() != worker->posz() || !order_station_valid( camp, *station ) ) {
                    add_msg( _( "Choose a safe workbench on the resident's loaded camp floor." ) );
                    break;
                }
                const auto abs = get_map().get_abs( *station );
                bool reserved = false;
                for( const npc_ptr &other : residents ) {
                    if( other && other != worker && ( work_setting( *other, "imm_camp_order_mode", 0, 3 ) ||
                        work_setting( *other, "imm_camp_order_pending", 0, 1 ) || !local_queue( *other ).empty() ) ) {
                        const diag_value *v = other->maybe_get_value( "imm_camp_order_station" );
                        reserved |= v && v->is_tripoint() && v->tripoint() == abs;
                    }
                }
                if( reserved || !query_yn( _( "Replace this resident's production order? Existing unfinished crafts remain." ) ) ) {
                    break;
                }
                const int generation = work_setting( *worker, "imm_camp_order_generation", 0, 1000000 );
                worker->set_value( "imm_camp_order_generation", generation % 1000000 + 1 );
                worker->set_value( "imm_camp_order_mode", state.order_mode + 1 );
                worker->set_value( "imm_camp_order_recipe", state.production_recipe.str() );
                worker->set_value( "imm_camp_order_station", abs );
                worker->set_value( "imm_camp_order_count", state.order_count );
                worker->set_value( "imm_camp_order_pending", 0 );
                worker->set_value( "imm_camp_order_completed", 0 );
                worker->set_value( "imm_camp_order_paused", 0 );
                break;
            }
            case action::craft:
            case action::craft_at: {
                const auto residents = camp.get_npcs_assigned();
                if( state.resident < 0 || state.resident >= static_cast<int>( residents.size() ) ) {
                    break;
                }
                const npc_ptr &worker = residents[state.resident];
                if( !worker || !worker->is_active() || worker->has_companion_mission() ||
                    worker->has_player_activity() || worker->has_destination() ) {
                    break;
                }
                std::optional<tripoint_bub_ms> station;
                if( state.next == action::craft_at ) {
                    station = g->look_around();
                    if( !station ) {
                        break;
                    }
                    map &here = get_map();
                    if( !here.inbounds( *station ) || station->z() != worker->posz() ||
                        square_dist( *station, worker->pos_bub() ) > 1 ||
                        !here.furn( *station ).obj().workbench || here.dangerous_field_at( *station ) ) {
                        add_msg( _( "Choose a safe workbench adjacent to the resident." ) );
                        break;
                    }
                }
                worker->do_npc_craft( station );
                break;
            }
        }
    }
}
} // namespace immersion_camp
#endif
