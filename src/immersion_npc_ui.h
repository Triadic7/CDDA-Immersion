#pragma once
#ifndef CATA_SRC_IMMERSION_NPC_UI_H
#define CATA_SRC_IMMERSION_NPC_UI_H

#include <algorithm>
#include <array>
#include <optional>
#include "game.h"
#include "output.h"
#include "debug.h"
#include "skill.h"
#include "immersion_humanity.h"
#include "immersion_autonomy.h"
#include "immersion_life.h"
#include "immersion_ui.h"
#include "input_context.h"
#include "item_location.h"
#include "mutation.h"
#include "map.h"
#include "messages.h"
#include "npc.h"
#include "overmapbuffer.h"
#include "uilist.h"
#include "ui_manager.h"

namespace immersion_humanity
{
inline const char *habit_name( habit h )
{
    switch( h ) {
        case habit::homebody: return _( "Homebody" );
        case habit::wanderer: return _( "Wanderer" );
        case habit::sociable: return _( "Sociable" );
        case habit::loner: return _( "Loner" );
        case habit::organized: return _( "Organized" );
        case habit::disorganized: return _( "Disorganized" );
        case habit::hardworking: return _( "Hardworking" );
        case habit::laid_back: return _( "Laid-back" );
        case habit::curious: return _( "Curious" );
    }
    return "";
}
inline const char *memory_name( event_kind kind )
{
    switch( kind ) {
        case event_kind::chat: return _( "Conversation" );
        case event_kind::treatment: return _( "Received treatment" );
        case event_kind::attack: return _( "Was attacked" );
        case event_kind::death: return _( "Witnessed death" );
        case event_kind::shared_food: return _( "Received food" );
        case event_kind::shared_supplies: return _( "Received supplies" );
    }
    return "";
}
inline const char *relationship_name( int affinity )
{
    if( affinity >= 50 ) { return _( "Close friend" ); }
    if( affinity >= 20 ) { return _( "Friend" ); }
    if( affinity <= -50 ) { return _( "Rival" ); }
    if( affinity <= -20 ) { return _( "Dislikes" ); }
    return _( "Acquaintance" );
}

inline const char *objective_name( immersion_autonomy::goal current )
{
    using immersion_autonomy::goal;
    switch( current ) {
        case goal::storage: return _( "Organizing belongings" );
        case goal::repair: return _( "Repairing equipment" );
        case goal::meal: return _( "Preparing food" );
        case goal::water: return _( "Treating water" );
        case goal::security: return _( "Securing shelter" );
        case goal::study: return _( "Studying" );
        case goal::leisure: return _( "Reading for pleasure" );
        case goal::music: return _( "Listening to music" );
        case goal::rest: return _( "Resting" );
        case goal::explore: return _( "Exploring nearby" );
        case goal::return_home: return _( "Returning to shelter" );
        case goal::social: return _( "Socializing" );
        case goal::sleep: return _( "Sleeping" );
        case goal::care: return _( "Treating a survivor" );
        case goal::rebuild: return _( "Rebuilding shelter furniture" );
        case goal::fabricate: return _( "Making community supplies" );
        case goal::none: return _( "No personal objective" );
    }
    return "";
}
inline const char *profession_name( immersion_life::profession role )
{
    using immersion_life::profession;
    switch( role ) {
        case profession::medic: return _( "Field medic" );
        case profession::mechanic: return _( "Vehicle mechanic" );
        case profession::electrician: return _( "Electronics technician" );
        case profession::carpenter: return _( "Carpenter" );
        case profession::scout: return _( "Trail scout" );
        case profession::farmer: return _( "Grower" );
        case profession::cook: return _( "Camp cook" );
        case profession::tailor: return _( "Clothing repairer" );
        default: return _( "General survivor" );
    }
}
inline const char *ambition_name( immersion_life::ambition value )
{
    using immersion_life::ambition;
    switch( value ) {
        case ambition::keeper: return _( "Maintain shelter and belongings" );
        case ambition::scholar: return _( "Learn and study" );
        case ambition::maker: return _( "Maintain equipment" );
        case ambition::explorer: return _( "Explore surroundings" );
        case ambition::neighbor: return _( "Build a comfortable routine" );
        case ambition::provider: return _( "Provide for survival needs" );
    }
    return _( "Not yet selected" );
}
inline const char *shortage_name( immersion_life::need value )
{
    using immersion_life::need;
    switch( value ) {
        case need::none: return _( "No priority shortage" );
        case need::food: return _( "Food" );
        case need::medicine: return _( "Medicine" );
        case need::tools: return _( "Tools" );
        case need::materials: return _( "Repair materials" );
        case need::water: return _( "Drinking water" );
    }
    return _( "Not assessed" );
}
inline const char *storage_name( immersion_community::storage_kind kind )
{
    using immersion_community::storage_kind;
    switch( kind ) {
        case storage_kind::general: return _( "General storage" );
        case storage_kind::food: return _( "Kitchen supplies" );
        case storage_kind::water: return _( "Drinking water" );
        case storage_kind::medicine: return _( "Medical supplies" );
        case storage_kind::tools: return _( "Workshop tools" );
        case storage_kind::materials: return _( "Materials" );
        case storage_kind::books: return _( "Library" );
    }
    return _( "General storage" );
}
inline constexpr int classic_menu = -2;
inline constexpr int closed_menu = -1;
inline constexpr int storage_menu = -3;
inline constexpr int zones_menu = -4;

// Read-only information; all commands return the already validated native
// uilist entry identifier. No world actions execute inside drawing code.
class profile_window : public immersion_studio::window
{
    const npc &who;
    const std::vector<uilist_entry> &commands;
    int &tab;
    int &result;
    bool &done;
    const bool trusted;

    cataimgui::bounds get_bounds() override {
        return studio_bounds( 80, 76 );
    }
    // Session preferences are deliberately separate from world simulation.
    inline static bool community_assigned_only = false;
    inline static bool community_available_only = false;
    inline static std::array<char, 128> community_search{};
    bool community_dashboard = false;
    struct priority_edit {
        int resident;
        immersion_life::need resource;
        int value;
    };
    std::optional<priority_edit> pending_priority;
    std::optional<std::pair<int, bool>> pending_care;
    struct permission_edit {
        ally_rule rule;
        bool enabled;
    };
    std::optional<permission_edit> pending_permission;
    void permission_controls() {
        if( !who.is_player_ally() || who.is_enemy() || !who.is_active() ) { return; }
        if( !ImGui::CollapsingHeader( _( "Companion permissions" ) ) ) { return; }
        const std::pair<ally_rule, const char *> rules[] = {
            { ally_rule::allow_pick_up, _( "Collect items" ) },
            { ally_rule::allow_sleep, _( "Sleep when needed" ) },
            { ally_rule::close_doors, _( "Close doors" ) },
            { ally_rule::lock_doors, _( "Lock doors" ) },
            { ally_rule::allow_pulp, _( "Pulp corpses" ) }
        };
        for( const auto &entry : rules ) {
            bool enabled = who.rules.has_flag( entry.first, false );
            const bool override_enabled = who.rules.has_override_enable( entry.first );
            ImGui::BeginDisabled( override_enabled );
            if( ImGui::Checkbox( entry.second, &enabled ) ) {
                pending_permission = permission_edit{ entry.first, enabled };
            }
            ImGui::EndDisabled();
            if( override_enabled ) {
                ImGui::SameLine();
                ImGui::TextDisabled( "%s", _( "Temporary override active" ) );
            }
        }
    }
    void work_controls( const npc &resident ) {
        using immersion_life::need;
        if( !immersion_life::may_suggest_work( resident ) ) {
            return;
        }
        ImGui::PushID( resident.getID().get_value() );
        if( ImGui::CollapsingHeader( _( "Voluntary work priorities" ) ) ) {
            ImGui::TextWrapped( "%s", _( "Personal needs and direct orders take precedence." ) );
            if( resident.maybe_get_value( immersion_life::community_key ) ) {
                bool care = immersion_life::community_care_enabled( resident );
                if( ImGui::Checkbox( _( "Participate in volunteer medical care" ), &care ) ) {
                    pending_care = std::make_pair( resident.getID().get_value(), care );
                }
            }
            for( const need resource : { need::food, need::water, need::medicine, need::tools, need::materials } ) {
                ImGui::PushID( static_cast<int>( resource ) );
                int value = immersion_life::work_priority( resident, resource );
                const char *choices[] = { _( "Off" ), _( "Normal" ), _( "Preferred" ), _( "High" ) };
                if( ImGui::Combo( shortage_name( resource ), &value, choices, 4 ) ) {
                    pending_priority = priority_edit{ resident.getID().get_value(), resource, value };
                }
                ImGui::PopID();
            }
        }
        ImGui::PopID();
    }
    void community_panel() {
        if( !trusted && !debug_mode ) {
            ImGui::TextUnformatted( _( "Get to know this survivor first." ) );
            return;
        }
        work_controls( who );
        permission_controls();
        if( who.is_player_ally() && who.assigned_camp ) {
            if( ImGui::Button( _( "Manage camp zones" ) ) ) { result = zones_menu; done = true; }
        }
        if( immersion_life::may_suggest_work( who ) && who.maybe_get_value( immersion_life::community_key ) ) {
            if( ImGui::Button( _( "Manage shared storage" ) ) ) {
                result = storage_menu;
                done = true;
            }
            ImGui::TextDisabled( "%s", _( "Choose an empty nearby indoor tile." ) );
        }
        if( who.maybe_get_value( immersion_life::community_key ) ) {
            if( const auto *view = overmap_buffer.immersion_community_view( who ) ) {
                ImGui::Text( _( "Observed residents: %d" ), view->residents );
                const auto zones = overmap_buffer.immersion_storage_sites( who );
                ImGui::Text( _( "Registered shared storage locations: %d" ),
                    static_cast<int>( zones.size() ) );
                if( ImGui::CollapsingHeader( _( "Storage by category" ) ) ) {
                    using immersion_community::storage_kind;
                    std::array<int, 7> counts{};
                    for( const auto &tile : zones ) {
                        ++counts[static_cast<std::size_t>( overmap_buffer.immersion_storage_kind( who, tile ) )];
                    }
                    for( std::size_t i = 0; i < counts.size(); ++i ) {
                        ImGui::Text( "%s: %d", storage_name( static_cast<storage_kind>( i ) ), counts[i] );
                    }
                }
                ImGui::TextWrapped( "%s", _( "Last observed shared supplies plus each member's personal reserve allowance. Private surplus is not communal stock." ) );
                ImGui::Text( _( "Observation age: %d minutes" ),
                    to_minutes<int>( calendar::turn - view->observed ) );
                ImGui::TextUnformatted( view->dangerous ? _( "Danger observed" ) :
                    _( "No immediate danger observed at last census" ) );
                for( const auto &d : immersion_community::demands( view->work_supplies, view->residents ) ) {
                    const std::string label = string_format( "%s  %d / %d",
                            shortage_name( d.resource ), d.available, d.target );
                    const float fill = d.target > 0 ? std::min( 1.0f,
                                       static_cast<float>( d.available ) / d.target ) : 1.0f;
                    ImGui::ProgressBar( fill, ImVec2( -1.0f, 0.0f ), label.c_str() );
                    ImGui::TextDisabled( _( "In shared storage: %d" ),
                        immersion_community::observed_stock( view->shared_storage, d.resource ) );
                }
                if( view->food_forecast.known || view->water_forecast.known ) {
                    ImGui::TextWrapped( "%s", _( "Six-hour reserve projection from observed net losses; future deliveries are not assumed." ) );
                    if( view->food_forecast.known ) {
                        ImGui::Text( _( "Food: %d" ), view->food_forecast.projected_six_hours );
                    }
                    if( view->water_forecast.known ) {
                        ImGui::Text( _( "Water: %d" ), view->water_forecast.projected_six_hours );
                    }
                }
                ImGui::Separator();
                if( ImGui::CollapsingHeader( _( "Observed facilities" ) ) ) {
                    using immersion_community::facility;
                    const std::pair<facility, const char *> rows[] = {
                        { facility::kitchen, _( "Kitchen fixtures" ) },
                        { facility::workshop, _( "Workbenches" ) },
                        { facility::library, _( "Bookcases" ) },
                        { facility::water, _( "Water fixtures" ) },
                        { facility::medical, _( "Medical furniture" ) },
                        { facility::rest, _( "Seating" ) },
                        { facility::sleeping, _( "Beds" ) },
                        { facility::storage, _( "Storage furniture" ) }
                    };
                    std::array<int, immersion_community::facility_count> missing{}, stale{}, uses{};
                    for( const auto &record : overmap_buffer.immersion_facility_memory( who ) ) {
                        const auto index = static_cast<std::size_t>( record.second.kind );
                        if( index == 0 || index >= missing.size() ) { continue; }
                        uses[index] += record.second.completed_uses;
                        const auto state = immersion_community::memory_state( immersion_autonomy::now(),
                            to_turn<int>( record.second.observed ), record.second.missing );
                        if( state == immersion_community::facility_state::missing ) { ++missing[index]; }
                        if( state == immersion_community::facility_state::stale ||
                            state == immersion_community::facility_state::unknown ) { ++stale[index]; }
                    }
                    for( const auto &row : rows ) {
                        const auto index = static_cast<std::size_t>( row.first );
                        ImGui::Text( "%s: %d", row.second, view->facilities[index] );
                        if( uses[index] > 0 ) {
                            ImGui::SameLine();
                            ImGui::TextDisabled( _( "%d completed uses (remembered)" ), uses[index] );
                        }
                        if( missing[index] || stale[index] ) {
                            ImGui::SameLine();
                            ImGui::TextDisabled( _( "%d missing, %d unverified" ), missing[index], stale[index] );
                        }
                    }
                    ImGui::Text( _( "Observed security rating: %d" ), view->observed_defenses );
                    ImGui::TextWrapped( "%s", _( "Fixtures alone do not establish running water, working appliances, or available tools." ) );
                }
                for( const auto &job : view->jobs ) {
                    if( job.id == who.getID().get_value() ) {
                        ImGui::TextWrapped( _( "Assigned supply objective: %s" ), shortage_name( job.job ) );
                        if( job.job != immersion_life::need::none ) {
                            ImGui::TextDisabled( "%s", overmap_buffer.immersion_community_need( who ) == job.job ?
                                _( "Authorized by observed work board" ) : _( "Awaiting revalidation" ) );
                        }
                    }
                }
                if( ImGui::CollapsingHeader( _( "Known community members" ), ImGuiTreeNodeFlags_DefaultOpen ) ) {
                    ImGui::InputTextWithHint( "##community_search", _( "Find a known resident..." ),
                        community_search.data(), community_search.size() );
                    ImGui::Checkbox( _( "Assigned supply work only" ), &community_assigned_only );
                    ImGui::SameLine();
                    ImGui::Checkbox( _( "Available only" ), &community_available_only );
                    if( ImGui::Button( _( "Clear filters" ) ) ) {
                        community_search.fill( 0 );
                        community_assigned_only = false;
                        community_available_only = false;
                    }
                    // Show only known active survivors. The census does not
                    // grant player knowledge of unseen people or remote work.
                    int known = 0;
                    for( const npc &member : g->all_npcs() ) {
                        if( !member.is_active() || member.is_dead_state() ||
                            ( !member.get_known_to_u() && !debug_mode && &member != &who ) ||
                            !lcmatch( member.get_name(), community_search.data() ) ) {
                            continue;
                        }
                        for( const auto &job : view->jobs ) {
                            if( job.id == member.getID().get_value() &&
                                ( !community_assigned_only || job.job != immersion_life::need::none ) &&
                                ( !community_available_only || job.available ) ) {
                                ++known;
                                ImGui::PushID( member.getID().get_value() );
                                ImGui::TextWrapped( "%s — %s", member.get_name().c_str(),
                                    profession_name( job.role ) );
                                if( immersion_life::may_suggest_work( member ) &&
                                    ImGui::BeginPopupContextItem( "resident_work" ) ) {
                                    work_controls( member );
                                    ImGui::EndPopup();
                                }
                                ImGui::TextWrapped( "  %s | %s",
                                    shortage_name( job.job ),
                                    objective_name( immersion_autonomy::current( member ) ) );
                                if( job.job != immersion_life::need::none ) {
                                    const auto order = immersion_life::work_progress( member );
                                    ImGui::TextDisabled( _( "Delivered %d/%d units; collected %d" ),
                                        order.delivered, order.requested, order.collected );
                                    using immersion_community::work_stage;
                                    const char *stage = "";
                                    switch( order.stage ) {
                                        case work_stage::requested: stage = _( "Requested" ); break;
                                        case work_stage::collecting: stage = _( "Collecting" ); break;
                                        case work_stage::produced: stage = _( "Produced locally" ); break;
                                        case work_stage::regional_planned: stage = _( "Expedition planned" ); break;
                                        case work_stage::regional_travelling: stage = _( "Travelling" ); break;
                                        case work_stage::surveyed: stage = _( "Surveyed; supplies unverified" ); break;
                                        case work_stage::blocked: stage = _( "Route blocked" ); break;
                                        case work_stage::complete: stage = _( "Delivered" ); break;
                                    }
                                    ImGui::TextDisabled( "%s", stage );
                                    if( member.maybe_get_value( immersion_life::work_local_pending_key ) ) {
                                        ImGui::TextDisabled( "%s", _( "Awaiting local verification" ) );
                                    }
                                }
                                if( immersion_life::rebuild_supply_live( member ) ) {
                                    ImGui::TextDisabled( "%s", _( "Collecting construction supplies" ) );
                                }
                                if( !job.available ) {
                                    ImGui::TextDisabled( "%s", _( "Unavailable at last assessment" ) );
                                }
                                ImGui::PopID();
                                break;
                            }
                        }
                    }
                    if( known == 0 ) {
                        ImGui::TextUnformatted( _( "No other known local members." ) );
                    }
                }
            } else {
                ImGui::TextWrapped( "%s", _( "No recent verified community census. Supplies unknown." ) );
                const auto remembered = overmap_buffer.immersion_facility_memory( who );
                if( !remembered.empty() ) {
                    ImGui::TextDisabled( _( "Remembered facilities and fixtures: %d (not a current inspection)" ),
                                         static_cast<int>( remembered.size() ) );
                }
            }
         } else {
            ImGui::TextWrapped( "%s", _( "This survivor has no known shared shelter affiliation." ) );
        }
    }

    void overview() {
        if( !trusted && !debug_mode ) {
            ImGui::TextWrapped( "%s", _( "Get to know this survivor to learn more." ) );
            return;
        }
        ImGui::TextWrapped( "%s", who.describe_mission().c_str() );
        if( immersion_life::rebuild_supply_live( who ) ) {
            ImGui::TextUnformatted( _( "Collecting supplies for shelter reconstruction" ) );
        }
        if( who.in_sleep_state() ) {
            ImGui::TextUnformatted( _( "Sleeping" ) );
        } else if( who.maybe_get_value( "imm_auto_facility" ) ) {
            ImGui::TextUnformatted( _( "Approaching a suitable workstation or seat" ) );
        } else if( immersion_autonomy::current( who ) != immersion_autonomy::goal::none ) {
            ImGui::TextUnformatted( objective_name( immersion_autonomy::current( who ) ) );
        } else if( who.maybe_get_value( immersion_autonomy::music_key ) ) {
            ImGui::TextUnformatted( _( "Listening to music" ) );
        }
        ImGui::Separator();
        ImGui::Text( _( "Profession: %s" ), profession_name( immersion_life::role( who ) ) );
        const int ambition = immersion_autonomy::number( who, immersion_life::ambition_key, -1 );
        if( ambition >= 0 && ambition <= static_cast<int>( immersion_life::ambition::provider ) ) {
            ImGui::TextWrapped( _( "Personal ambition: %s" ),
                               ambition_name( static_cast<immersion_life::ambition>( ambition ) ) );
        }
        const int need = immersion_autonomy::number( who, immersion_life::need_key, -1 );
        ImGui::Text( _( "Last assessed carried supplies: %s" ),
                     shortage_name( static_cast<immersion_life::need>( need ) ) );
        if( who.maybe_get_value( immersion_life::community_key ) ) {
            ImGui::TextUnformatted( _( "Shared shelter affiliation" ) );
        }
        if( who.maybe_get_value( immersion_life::return_key ) ) {
            ImGui::TextUnformatted( _( "Intends to return to shelter" ) );
        }
        if( who.in_sleep_state() ) {
            ImGui::TextUnformatted( _( "Available for personal tasks after waking" ) );
        } else if( !who.is_safe() ) {
            ImGui::TextUnformatted( _( "Personal tasks interrupted by danger" ) );
        } else if( who.get_hunger() >= 100 || who.get_thirst() >= 80 ) {
            ImGui::TextUnformatted( _( "Survival needs take priority" ) );
        } else if( who.activity && !immersion_autonomy::marked_activity( who ) ) {
            ImGui::TextUnformatted( _( "Working on a native activity or order" ) );
        } else if( immersion_autonomy::current( who ) == immersion_autonomy::goal::none &&
                   !immersion_autonomy::due( immersion_autonomy::now(),
                       immersion_autonomy::number( who, immersion_autonomy::next_key ) ) ) {
            ImGui::TextUnformatted( _( "Waiting for the next personal activity check" ) );
        }
        if( who.maybe_get_value( immersion_autonomy::idle_reason_key ) && !who.activity &&
            immersion_autonomy::current( who ) == immersion_autonomy::goal::none ) {
            using immersion_autonomy::idle_reason;
            const int reason = immersion_autonomy::number( who, immersion_autonomy::idle_reason_key );
            switch( static_cast<idle_reason>( reason ) ) {
                case idle_reason::disabled:
                    ImGui::TextUnformatted( _( "Local NPC autonomy is disabled" ) ); break;
                case idle_reason::ineligible:
                    ImGui::TextUnformatted( _( "No eligible local shelter routine" ) ); break;
                case idle_reason::unsafe:
                    ImGui::TextUnformatted( _( "Waiting for a safe area" ) ); break;
                case idle_reason::order:
                    ImGui::TextUnformatted( _( "Native task or order takes priority" ) ); break;
                case idle_reason::no_task:
                    ImGui::TextUnformatted( _( "No feasible task or safe destination found; will retry" ) ); break;
                default: break;
            }
        }
        if( debug_mode ) {
            namespace brain = immersion_npc_brain;
            using immersion_autonomy::number;
            ImGui::Separator();
            ImGui::TextUnformatted( _( "Decision engine (debug)" ) );
            const auto stage = static_cast<brain::dispatch_stage>( number( who, brain::dispatch_key ) );
            const char *dispatch = _( "Native fallback / no voluntary action" );
            switch( stage ) {
                case brain::dispatch_stage::evacuation: dispatch = _( "Evacuation" ); break;
                case brain::dispatch_stage::continuation: dispatch = _( "Continue current objective" ); break;
                case brain::dispatch_stage::logistics: dispatch = _( "Community logistics" ); break;
                case brain::dispatch_stage::social: dispatch = _( "Social activity" ); break;
                case brain::dispatch_stage::decision: dispatch = _( "Ranked objective" ); break;
                default: break;
            }
            ImGui::Text( "%s: %s", _( "Last voluntary dispatch" ), dispatch );
            const int selected = number( who, brain::selected_key, -1 );
            if( immersion_autonomy::valid_goal( selected ) && selected != 0 ) {
                ImGui::Text( "%s: %s", _( "Last selected objective" ),
                             objective_name( static_cast<immersion_autonomy::goal>( selected ) ) );
                ImGui::Text( "%s: %d", _( "Utility score" ), number( who, brain::score_key ) );
                ImGui::Text( "%s: %d", _( "Priority tier" ), number( who, brain::tier_key ) );
            }
            const int blocked = number( who, brain::blocked_key, -1 );
            if( immersion_autonomy::valid_goal( blocked ) && blocked != 0 ) {
                ImGui::Text( "%s: %s", _( "Last blocked objective" ),
                             objective_name( static_cast<immersion_autonomy::goal>( blocked ) ) );
            }
            ImGui::Text( "%s: %d", _( "Blocked alternatives" ),
                         number( who, brain::blocked_count_key ) );
            const auto result = static_cast<brain::outcome>( number( who, brain::last_outcome_key ) );
            const char *message = _( "No result recorded" );
            switch( result ) {
                case brain::outcome::completed: message = _( "Completed" ); break;
                case brain::outcome::interrupted: message = _( "Interrupted" ); break;
                case brain::outcome::blocked: message = _( "Blocked" ); break;
                case brain::outcome::arrived: message = _( "Reached facility; work pending" ); break;
                case brain::outcome::unconfirmed: message = _( "Unconfirmed native outcome" ); break;
                default: break;
            }
            ImGui::Text( "%s: %s", _( "Last result" ), message );
        }
        ImGui::Separator();
        const std::vector<trait_id> traits = who.get_mutations( true, true,
        []( const mutation_branch &m ) { return static_cast<bool>( m.personality_score ); } );
        for( const trait_id &t : traits ) {
            ImGui::TextUnformatted( who.mutation_name( t ).c_str() );
        }
        if( who.getID().is_valid() ) {
            for( int slot = 0; slot < 2; ++slot ) {
                ImGui::TextUnformatted( habit_name( habit_for( who.getID().get_value(), slot ) ) );
            }
        }
        ImGui::Separator();
        ImGui::TextWrapped( "%s", who.opinion_text().c_str() );
        ImGui::Text( _( "Morale: %d" ), who.get_morale_level() );
        ImGui::TextUnformatted( who.get_hunger() >= 100 ? _( "Hungry" ) : _( "Not hungry" ) );
        ImGui::TextUnformatted( who.get_thirst() >= 80 ? _( "Thirsty" ) : _( "Not thirsty" ) );
    }
    void skills() {
        const std::pair<const char *, const char *> skills[] = {
            { "survival", _( "Survival" ) }, { "fabrication", _( "Fabrication" ) },
            { "melee", _( "Melee" ) }, { "firstaid", _( "Health care" ) },
            { "mechanics", _( "Mechanics" ) }, { "gun", _( "Marksmanship" ) },
            { "cooking", _( "Cooking" ) }, { "tailor", _( "Tailoring" ) }
        };
        ImGui::TextUnformatted( _( "Practical / theoretical" ) );
        for( const auto &skill : skills ) {
            const skill_id id( skill.first );
            ImGui::Text( "%s: %.1f / %d", skill.second, who.get_skill_level( id ),
                         who.get_knowledge_level( id ) );
        }
    }
    void social() {
        const ledger entries = load( who );
        if( entries.empty() ) {
            ImGui::TextUnformatted( _( "No recorded contacts." ) );
        }
        for( const contact &c : entries ) {
            std::string name = string_format( _( "Survivor #%d (not nearby)" ), c.id );
            for( npc &known : g->all_npcs() ) {
                if( known.getID().get_value() == c.id ) {
                    name = known.disp_name();
                    break;
                }
            }
            ImGui::PushID( c.id );
            const std::string heading = name + " - " + relationship_name( c.affinity );
            if( ImGui::TreeNode( heading.c_str() ) ) {
                for( auto m = c.memories.rbegin(); m != c.memories.rend(); ++m ) {
                    ImGui::BulletText( "%s", memory_name( m->event ) );
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }
    void health() {
        // Keep the native medical precision rules: exact wound details are
        // available only via the existing Examine wounds/status commands.
        ImGui::TextUnformatted( who.hp_percentage() < 75 ? _( "Injured" ) : _( "Generally well" ) );
        ImGui::TextWrapped( "%s", _( "Use Examine wounds or Examine status for medical details." ) );
    }
    void gear() {
        const item_location weapon = who.get_wielded_item();
        ImGui::TextUnformatted( _( "Wielded" ) );
        if( weapon ) {
            immersion_ui::draw_item_text( weapon->tname(), *weapon, c_white );
        } else {
            ImGui::TextUnformatted( _( "Unarmed" ) );
        }
        ImGui::Text( _( "Inventory load: %.0f%%" ),
                     100.0 * who.immersion_load_pressure() );
    }
    void draw_controls() override {
        cataimgui::PushMonoFont();
        studio_font();
        const immersion_ui::accent_scope theme;
        ImGui::TextUnformatted( community_dashboard ? _( "Community management" ) :
                               who.disp_name().c_str() );
        ImGui::SameLine();
        if( ImGui::Button( _( "Classic (F8)" ) ) ) {
            result = classic_menu;
            done = true;
        }
        ImGui::SameLine();
        if( ImGui::Button( _( "Close" ) ) ) {
            done = true;
        }
        ImGui::Separator();
        if( community_dashboard ) {
            if( ImGui::Button( _( "Back to survivor profile" ) ) ) { community_dashboard = false; }
            ImGui::BeginChild( "community_dashboard_body" );
            community_panel();
            ImGui::EndChild();
            ImGui::PopFont();
            return;
        }
        // Ctrl+Tab follows the visible tab order, skipping inaccessible pages.
        if( !ImGui::GetIO().WantTextInput && ImGui::GetIO().KeyCtrl &&
            ImGui::IsKeyPressed( ImGuiKey_Tab, false ) ) {
            const int delta = ImGui::GetIO().KeyShift ? -1 : 1;
            std::vector<int> available;
            for( int col = 0; col < 6; ++col ) {
                const int i = studio().at( col );
                if( trusted || i == 0 || i == 5 ) { available.push_back( i ); }
            }
            if( trusted || debug_mode ) { available.push_back( 6 ); }
            const auto previous = std::find( available.begin(), available.end(), tab );
            const int index = previous == available.end() ? 0 :
                static_cast<int>( previous - available.begin() );
            const int count = static_cast<int>( available.size() );
            tab = available[( index + delta + count ) % count];
        }
        const char *tabs[] = { _( "Overview" ), _( "Skills" ), _( "Social" ), _( "Health" ),
                              _( "Gear" ), _( "Actions" ) };
        for( int col = 0; col < 6; ++col ) {
            const int i = studio().at( col );
            if( col ) { ImGui::SameLine(); }
            ImGui::BeginDisabled( !trusted && i > 0 && i < 5 );
            if( ImGui::Button( tabs[i] ) ) { tab = i; }
            ImGui::EndDisabled();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled( !trusted && !debug_mode );
        if( ImGui::Button( _( "Community" ) ) ) { tab = 6; }
        if( ImGui::IsItemHovered() ) {
            ImGui::SetTooltip( "%s", _( "Ctrl+Tab / Ctrl+Shift+Tab: next / previous page" ) );
        }
        if( tab == 6 ) {
            ImGui::SameLine();
            if( ImGui::Button( _( "Open dashboard" ) ) ) { community_dashboard = true; }
        }
        ImGui::EndDisabled();
        if( !trusted && ( ( tab > 0 && tab < 5 ) || tab == 6 ) && !debug_mode ) { tab = 5; }
        ImGui::Separator();
        ImGui::BeginChild( "npc_profile_body" );
        switch( tab ) {
            case 0: overview(); break;
            case 1: skills(); break;
            case 2: social(); break;
            case 3: health(); break;
            case 4: gear(); break;
            case 6: community_panel(); break;
            case 5:
                for( const uilist_entry &entry : commands ) {
                    ImGui::PushID( entry.retval );
                    ImGui::BeginDisabled( !entry.enabled );
                    if( ImGui::Selectable( entry.txt.c_str() ) && entry.enabled ) {
                        result = entry.retval;
                        done = true;
                    }
                    ImGui::EndDisabled();
                    ImGui::PopID();
                }
                break;
        }
        ImGui::EndChild();
        ImGui::PopFont();
    }

    public:
        // Apply after rendering; never mutate the world from an ImGui draw call.
        void apply_pending_priority() {
            if( pending_permission ) {
                for( npc &actor : g->all_npcs() ) {
                    if( actor.getID() == who.getID() && actor.is_player_ally() && actor.is_active() &&
                        !actor.is_enemy() && !actor.rules.has_override_enable( pending_permission->rule ) ) {
                        if( pending_permission->enabled ) { actor.rules.set_flag( pending_permission->rule ); }
                        else { actor.rules.clear_flag( pending_permission->rule ); }
                        break;
                    }
                }
                pending_permission.reset();
            }
            if( pending_care ) {
                for( npc &actor : g->all_npcs() ) {
                    if( actor.getID().get_value() == pending_care->first &&
                        immersion_life::may_suggest_work( actor ) ) {
                        actor.set_value( immersion_life::care_permission_key, pending_care->second ? 1 : 0 );
                        break;
                    }
                }
                pending_care.reset();
            }
            if( !pending_priority ) { return; }
            for( npc &actor : g->all_npcs() ) {
                if( actor.getID().get_value() == pending_priority->resident &&
                    immersion_life::set_work_priority( actor, pending_priority->resource,
                            pending_priority->value ) ) {
                    actor.set_value( immersion_autonomy::next_key, immersion_autonomy::now() );
                    if( const diag_value *membership = actor.maybe_get_value( immersion_life::community_key );
                        membership && membership->is_tripoint() ) {
                        overmap_buffer.immersion_note_community_change(
                            project_to<coords::omt>( membership->tripoint() ) );
                    }
                    break;
                }
            }
            pending_priority.reset();
        }
        profile_window( const npc &n, const std::vector<uilist_entry> &actions,
                        int &selected, int &choice, bool &finished, bool access ) :
            immersion_studio::window( "npc", "##ImmersionNPC", ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                    ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse ),
            who( n ), commands( actions ), tab( selected ), result( choice ), done( finished ),
            trusted( access ) {
            force_to_back = true;
        }
};

inline int show_profile( const npc &who, const std::vector<uilist_entry> &actions, bool trusted )
{
    static int last_tab = 0;
    int result = closed_menu;
    bool done = false;
    // Reuse the same existing F8/Esc bindings as the modern camp UI.
    input_context ctxt( "IMM_CAMP" );
    for( const char *a : { "QUIT", "IMM_VANILLA_MENU", "ANY_INPUT", "MOUSE_MOVE" } ) {
        ctxt.register_action( a );
    }
    ctxt.set_timeout( 16 );
    {
        profile_window window( who, actions, last_tab, result, done, trusted );
        while( window.get_is_open() && !done ) {
            ui_manager::redraw();
            window.apply_pending_priority();
            if( done ) { break; }
            const std::string key = ctxt.handle_input();
            if( !ImGui::GetIO().WantTextInput && ctxt.get_raw_input().type != input_event_t::mouse ) {
                if( key == "QUIT" ) { done = true; }
                if( key == "IMM_VANILLA_MENU" ) { result = classic_menu; done = true; }
                // Native hotkeys remain usable on all tabs.
                for( const uilist_entry &action : actions ) {
                    if( action.enabled && action.hotkey &&
                        *action.hotkey == ctxt.get_raw_input() ) {
                        result = action.retval;
                        done = true;
                        break;
                    }
                }
            }
        }
    }
    // The ImGui window must be gone before opening native tile/zone UI.
    if( result == zones_menu ) {
        if( who.is_active() && who.is_player_ally() && who.assigned_camp ) { g->zones_manager(); }
        return closed_menu;
    }
    if( result == storage_menu ) {
        if( const auto tile = g->look_around(); tile && who.is_active() ) {
            using immersion_community::storage_kind;
            const auto absolute = get_map().get_abs( *tile );
            const auto zones = overmap_buffer.immersion_storage_sites( who );
            const bool existing = std::find( zones.begin(), zones.end(), absolute ) != zones.end();
            uilist choices;
            choices.text = _( "Set storage category" );
            for( int i = 0; i <= static_cast<int>( storage_kind::books ); ++i ) {
                choices.addentry( i, true, -1, storage_name( static_cast<storage_kind>( i ) ) );
            }
            constexpr int remove_storage = 7;
            choices.addentry( remove_storage, existing, -1, _( "Remove designation" ) );
            choices.query();
            if( choices.ret < 0 ) { return closed_menu; }
            const bool remove = choices.ret == remove_storage;
            if( ( remove || immersion_community::valid_storage_kind( choices.ret ) ) &&
                overmap_buffer.immersion_toggle_storage_site( who, absolute,
                    remove ? storage_kind::general : static_cast<storage_kind>( choices.ret ), remove ) ) {
                add_msg( m_info, _( "Shared storage designation updated." ) );
            } else {
                add_msg( m_info, _( "That tile is not eligible for shared storage." ) );
            }
        }
        return closed_menu;
    }
    return result;
}
} // namespace immersion_humanity
#endif
