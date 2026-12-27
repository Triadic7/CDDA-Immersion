#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_UI_H
#define CATA_SRC_IMMERSION_CAMP_UI_H

#include <array>
#include <string>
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
#include "immersion_camp_schedule.h"
#include "immersion_camp_orders.h"
#include "recipe_dictionary.h"
#include "input_context.h"
#include "map.h"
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
enum class action { none, close, vanilla, zones, assign, inspect, place, erase, craft, craft_at, order, cancel_order };

struct session {
    std::array<char, 128> search{};
    int tab = 0;
    int category = 0;
    int selection = -1;
    int resident = 0;
    int placement_mode = 0;
    std::array<char, 128> recipe_search{};
    recipe_id production_recipe;
    int order_mode = 0;
    int order_count = 5;
    action next = action::none;
};

class camp_window : public cataimgui::window
{
    basecamp &camp;
    session &state;
    std::vector<npc_ptr> residents;
    std::vector<construction_category_id> categories;

    cataimgui::bounds get_bounds() override {
        const ImVec2 screen = ImGui::GetMainViewport()->Size;
        return { screen.x * .07f, screen.y * .08f, screen.x * .86f, screen.y * .84f };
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
        ImGui::Separator();
        command( _( "Native camp missions" ), action::vanilla );
    }

    void resident_list( bool priorities, bool schedule = false, bool production = false ) {
        if( residents.empty() ) {
            ImGui::TextUnformatted( _( "No assigned residents." ) );
            command( _( "Assign residents" ), action::assign );
            return;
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
                        command( _( "Stop future crafts" ), action::cancel_order );
                    }
                    ImGui::InputTextWithHint( "##recipe_search", _( "Search known recipes..." ),
                                              state.recipe_search.data(), state.recipe_search.size() );
                    if( ImGui::BeginChild( "##recipe_results", ImVec2( 0, 180 ), ImGuiChildFlags_Borders ) ) {
                        if( state.recipe_search[0] ) {
                            for( const recipe *r : n->get_group_available_recipes() ) {
                                if( order_recipe_supported( *r ) && lcmatch( r->result_name(), state.recipe_search.data() ) ) {
                                    ImGui::PushID( r->ident().c_str() );
                                    if( ImGui::Selectable( r->result_name().c_str(), state.production_recipe == r->ident() ) ) {
                                        state.production_recipe = r->ident();
                                    }
                                    ImGui::PopID();
                                }
                            }
                        }
                    }
                    ImGui::EndChild();
                    if( state.production_recipe.is_valid() ) {
                        ImGui::TextWrapped( "%s", state.production_recipe->result_name().c_str() );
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
                    ImGui::TextWrapped( "%s", _( "Requires a loaded safe workbench and reachable supplies. Stops when inputs are missing; only actual completed crafts count." ) );
                } else if( schedule ) {
                    ImGui::Separator();
                    int mode = work_setting( *n, "imm_camp_shift_mode", 0, 2 );
                    int start = work_setting( *n, "imm_camp_shift_start", 8, 23 );
                    int end = work_setting( *n, "imm_camp_shift_end", 17, 23 );
                    const char *modes[] = { _( "Any hour" ), _( "Daily work shift" ), _( "Pause new work" ) };
                    if( ImGui::Combo( _( "Work schedule" ), &mode, modes, 3 ) ) {
                        n->set_value( "imm_camp_shift_mode", mode );
                    }
                    if( mode == 1 ) {
                        if( ImGui::SliderInt( _( "Start hour" ), &start, 0, 23 ) ) {
                            n->set_value( "imm_camp_shift_start", start );
                        }
                        if( ImGui::SliderInt( _( "End hour" ), &end, 0, 23 ) ) {
                            n->set_value( "imm_camp_shift_end", end );
                        }
                    }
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
                        }
                        if( ImGui::IsItemHovered() ) {
                            ImGui::SetTooltip( _( "Native priority: %d" ), native );
                        }
                        ImGui::SameLine();
                        ImGui::TextUnformatted( player_activity( id ).get_verb().translated().c_str() );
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

    void architect() {
        ImGui::SetNextItemWidth( -1 );
        ImGui::InputTextWithHint( "##construction_search", _( "Search construction..." ),
                                  state.search.data(), state.search.size() );
        state.category = std::clamp( state.category, 0, static_cast<int>( categories.size() ) );
        const std::string current = state.category == 0 ? _( "All categories" ) :
                                    categories[state.category - 1]->name();
        if( ImGui::BeginCombo( "##category", current.c_str() ) ) {
            if( ImGui::Selectable( _( "All categories" ), state.category == 0 ) ) {
                state.category = 0;
            }
            for( size_t i = 0; i < categories.size(); ++i ) {
                if( ImGui::Selectable( categories[i]->name().c_str(),
                                      state.category == static_cast<int>( i + 1 ) ) ) {
                    state.category = i + 1;
                }
            }
            ImGui::EndCombo();
        }
        const auto &all = get_constructions();
        if( ImGui::BeginTable( "construction_catalog", 2, ImGuiTableFlags_Resizable |
                               ImGuiTableFlags_BordersInnerV ) ) {
            const float height = std::max( 60.f, ImGui::GetContentRegionAvail().y -
                                           ImGui::GetFrameHeightWithSpacing() * 2 );
            ImGui::TableNextColumn();
            ImGui::BeginChild( "catalog_list", ImVec2( 0, height ), ImGuiChildFlags_Borders );
            for( size_t i = 0; i < all.size(); ++i ) {
                const construction &con = all[i];
                if( !con.on_display || ( state.category != 0 &&
                    con.category != categories[state.category - 1] ) ) {
                    continue;
                }
                const std::string label = con.group->name() +
                                          ( con.post_terrain.empty() ? "" : " — " + con.post_terrain );
                if( !lcmatch( label, state.search.data() ) ) {
                    continue;
                }
                ImGui::PushID( static_cast<int>( i ) );
                if( ImGui::Selectable( label.c_str(), state.selection == static_cast<int>( i ) ) ) {
                    state.selection = i;
                }
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::TableNextColumn();
            ImGui::BeginChild( "catalog_cost", ImVec2( 0, height ), ImGuiChildFlags_Borders );
            if( state.selection >= 0 && state.selection < static_cast<int>( all.size() ) ) {
                const construction &con = all[state.selection];
                ImGui::TextWrapped( "%s", con.group->name().c_str() );
                ImGui::TextWrapped( "%s", con.pre_note.translated().c_str() );
                const time_duration duration = time_duration::from_moves( con.time );
                ImGui::Text( _( "Base labor: %s" ), to_string( duration ).c_str() );
                ImGui::Text( _( "Estimated camp food: %d kcal" ),
                             camp.time_to_food( duration, con.activity_level ) );
                for( const auto &skill : con.required_skills ) {
                    ImGui::Text( "%s: %d", skill.first->name().c_str(), skill.second );
                }
                const std::string requirements = con.requirements->list_all();
                cataimgui::draw_colored_text( requirements, c_light_gray,
                                             ImGui::GetContentRegionAvail().x );
                ImGui::Separator();
                ImGui::TextUnformatted( _( "Residents meeting skill requirements:" ) );
                for( const npc_ptr &r : residents ) {
                    if( r && std::all_of( con.required_skills.begin(), con.required_skills.end(),
                    [&]( const auto &skill ) { return r->get_skill_level( skill.first ) >= skill.second; } ) ) {
                        ImGui::TextUnformatted( r->disp_name().c_str() );
                    }
                }
                const char *modes[] = { _( "Single tile" ), _( "Line" ), _( "Filled rectangle" ) };
                ImGui::Combo( _( "Placement" ), &state.placement_mode, modes, 3 );
                command( _( "Place blueprint on map" ), action::place );
                ImGui::SameLine();
                command( _( "Remove blueprint zone" ), action::erase );
                ImGui::TextWrapped( "%s", _( "Blueprints reserve no materials. Workers use native construction jobs, paths and requirements." ) );
            }
            ImGui::EndChild();
            ImGui::EndTable();
        }
    }

    void zone_list() {
        command( _( "Open native zone manager" ), action::zones );
        for( const auto &ref : zone_manager::get_manager().get_zones( camp.get_owner() ) ) {
            const zone_data &zone = ref.get();
            if( camp.point_within_camp( coords::project_to<coords::omt>( zone.get_start_point() ) ) ) {
                ImGui::TextWrapped( "%s — %s", zone.get_name().c_str(), zone.get_type()->name().c_str() );
            }
        }
    }

    void draw_controls() override {
        cataimgui::PushMonoFont();
        const immersion_ui::accent_scope theme;
        ImGui::TextUnformatted( camp.camp_name().c_str() );
        const char *tabs[] = { _( "Overview" ), _( "Residents" ), _( "Architect" ), _( "Zones" ),
                              _( "Work" ), _( "Schedule" ), _( "Production" ) };
        for( int i = 0; i < 7; ++i ) {
            if( i ) {
                ImGui::SameLine();
            }
            const bool selected = state.tab == i;
            if( selected ) {
                ImGui::PushStyleColor( ImGuiCol_Button, ImGui::GetStyleColorVec4( ImGuiCol_ButtonActive ) );
            }
            if( ImGui::Button( tabs[i] ) ) {
                state.tab = i;
            }
            if( selected ) {
                ImGui::PopStyleColor();
            }
        }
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
        }
        ImGui::PopFont();
    }

    public:
        camp_window( basecamp &c, session &s ) :
            window( "##ImmersionCamp", ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse ), camp( c ), state( s ),
            residents( c.get_npcs_assigned() ) {
            force_to_back = true;
            for( const construction_category &category : construction_categories::get_all() ) {
                categories.push_back( category.id );
            }
        }
};

inline void place_blueprint( basecamp &camp, const session &state )
{
    const auto &all = get_constructions();
    if( state.selection < 0 || state.selection >= static_cast<int>( all.size() ) ) {
        return;
    }
    const construction &con = all[state.selection];
    const auto first = g->look_around();
    if( !first ) {
        return;
    }
    const auto last = state.placement_mode != 0 ? g->look_around() : first;
    if( !last ) {
        return;
    }
    map &here = get_map();
    const tripoint_bub_ms lo( std::min( first->x(), last->x() ),
                              std::min( first->y(), last->y() ), first->z() );
    const tripoint_bub_ms hi( std::max( first->x(), last->x() ),
                              std::max( first->y(), last->y() ), first->z() );
    if( first->z() != last->z() || !here.inbounds( lo ) || !here.inbounds( hi ) ||
        ( hi.x() - lo.x() + 1 ) * ( hi.y() - lo.y() + 1 ) > 576 ) {
        add_msg( _( "Select up to 576 tiles on a single loaded floor." ) );
        return;
    }
    zone_manager &mgr = zone_manager::get_manager();
    const zone_type_id type( "CONSTRUCTION_BLUEPRINT" );
    std::vector<tripoint_bub_ms> tiles;
    if( state.placement_mode == 1 ) {
        tiles.push_back( *first );
        for( const tripoint &p : line_to( first->raw(), last->raw() ) ) {
            if( p != first->raw() ) {
                tiles.emplace_back( p );
            }
        }
    } else {
        for( int y = lo.y(); y <= hi.y(); ++y ) {
            for( int x = lo.x(); x <= hi.x(); ++x ) {
                tiles.emplace_back( x, y, lo.z() );
            }
        }
    }
    for( const tripoint_bub_ms &p : tiles ) {
        const auto abs = here.get_abs( p );
        if( !camp.point_within_camp( coords::project_to<coords::omt>( abs ) ) ||
            here.veh_at( p ) || mgr.get_zone_at( abs, type, camp.get_owner() ) ) {
            add_msg( _( "Blueprint overlaps a vehicle, another blueprint, or lies outside camp." ) );
            return;
        }
    }
    const auto add_zone = [&]( const tripoint_bub_ms &a, const tripoint_bub_ms &b ) {
        mgr.add( con.group->name(), type, camp.get_owner(), false, true, here.get_abs( a ),
                 here.get_abs( b ), make_shared_fast<blueprint_options>( con.post_terrain, con.group, con.id ),
                 true );
    };
    if( state.placement_mode == 1 ) {
        for( const tripoint_bub_ms &p : tiles ) {
            add_zone( p, p );
        }
    } else {
        add_zone( lo, hi );
    }
    mgr.save_zones();
}

inline void erase_blueprint( basecamp &camp )
{
    const auto pos = g->look_around();
    if( !pos ) {
        return;
    }
    const tripoint_abs_ms abs = get_map().get_abs( *pos );
    if( !camp.point_within_camp( coords::project_to<coords::omt>( abs ) ) ) {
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
            mgr.save_zones();
            return;
        }
    }
}

// Return false to open the original bulletin board after the ImGui window is gone.
inline bool show( basecamp &camp )
{
    session state;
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
        switch( state.next ) {
            case action::vanilla: return false;
            case action::close:
            case action::none: return true;
            case action::zones: g->zones_manager(); break;
            case action::assign: camp.worker_assignment_ui(); break;
            case action::inspect: {
                const auto residents = camp.get_npcs_assigned();
                if( state.resident >= 0 && state.resident < static_cast<int>( residents.size() ) &&
                    residents[state.resident] ) {
                    residents[state.resident]->disp_info();
                }
                break;
            }
            case action::place: place_blueprint( camp, state ); break;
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
                    if( other && other != worker && work_setting( *other, "imm_camp_order_mode", 0, 3 ) ) {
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
