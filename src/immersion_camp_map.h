#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_MAP_H
#define CATA_SRC_IMMERSION_CAMP_MAP_H

#include <cmath>
#include <set>
#include <tuple>
#include "npc.h"
#include "avatar.h"
#include "basecamp.h"
#include "clzones.h"
#include "construction.h"
#include "construction_group.h"
#include "immersion_camp_plan.h"
#include "map.h"
#include "map_memory.h"
#include "mapdata.h"
#include "memory_fast.h"
#include "vpart_position.h"
#include "cata_imgui.h"
#ifdef TILES
#include "cata_tiles.h"
#include "sdltiles.h"
#endif

namespace immersion_camp
{
struct planner_state {
    std::optional<tripoint_abs_ms> center;
    std::optional<tripoint_bub_ms> anchor;
    std::optional<tripoint_bub_ms> hover;
    std::vector<tripoint_bub_ms> pending;
    int zoom = 28;
    float pan_x = 0;
    float pan_y = 0;
    int opacity = 75;
    std::set<zone_type_id> hidden;
    std::string feedback;
    bool show_zones = true;
    std::vector<tripoint_bub_ms> undo;
    std::vector<tripoint_bub_ms> redo;
    std::vector<tripoint_bub_ms> clipboard;
    bool paste_armed = false;
    bool has_undo = false;
    bool has_redo = false;
    void replace_draft( std::vector<tripoint_bub_ms> next ) {
        undo = std::move( pending );
        pending = std::move( next );
        redo.clear();
        has_undo = true;
        has_redo = false;
    }
    void clear_draft() {
        pending.clear();
        undo.clear();
        redo.clear();
        clipboard.clear();
        anchor.reset();
        paste_armed = has_undo = has_redo = false;
    }
};

// Local plans may extend into adjacent overmap tiles; NPCs still use native
// job search distance and pathfinding. Restrict editing to the loaded map.
inline bool planning_area( const basecamp &camp, const tripoint_abs_ms &p )
{
    const auto om = coords::project_to<coords::omt>( p );
    const auto base = camp.camp_omt_pos();
    return camp.point_within_camp( om ) ||
           ( std::abs( om.x() - base.x() ) <= 1 && std::abs( om.y() - base.y() ) <= 1 );
}

inline bool known_tile( map &here, const tripoint_bub_ms &p )
{
    return here.inbounds( p ) && ( get_avatar().sees( here, p ) ||
            !get_avatar().get_memorized_tile( here.get_abs( p ) ).get_ter_id().empty() );
}

inline bool plan_tile_valid( basecamp &camp, const tripoint_bub_ms &p, bool blueprint = true )
{
    map &here = get_map();
    if( !known_tile( here, p ) || !planning_area( camp, here.get_abs( p ) ) ||
        here.veh_at( p ) ) {
        return false;
    }
    return !blueprint || !zone_manager::get_manager().get_zone_at( here.get_abs( p ),
            zone_type_id( "CONSTRUCTION_BLUEPRINT" ), camp.get_owner() );
}

inline unsigned zone_color( const zone_type_id &type, int alpha )
{
    // Stable per-type color, independent of zone insertion order and localization.
    unsigned hash = 2166136261u;
    for( unsigned char c : type.str() ) {
        hash = ( hash ^ c ) * 16777619u;
    }
    const unsigned colors[] = { IM_COL32( 230, 160, 70, 0 ), IM_COL32( 90, 200, 115, 0 ),
                               IM_COL32( 75, 155, 240, 0 ), IM_COL32( 200, 110, 220, 0 ),
                               IM_COL32( 225, 215, 80, 0 ), IM_COL32( 60, 205, 210, 0 ),
                               IM_COL32( 240, 105, 115, 0 ), IM_COL32( 150, 170, 240, 0 ) };
    return colors[hash % 8] | ( static_cast<unsigned>( std::clamp( alpha, 0, 255 ) ) << IM_COL32_A_SHIFT );
}

inline bool commit_plan( basecamp &camp, planner_state &state, const construction &con )
{
    if( state.pending.empty() || !std::all_of( state.pending.begin(), state.pending.end(),
    [&]( const auto &p ) { return plan_tile_valid( camp, p ); } ) ) {
        state.feedback = _( "Cannot place: red tiles are unknown, occupied by vehicles/blueprints or outside the local camp area." );
        return false;
    }
    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    const auto runs = zone_runs( state.pending );
    for( const auto &run : runs ) {
        mgr.add( con.group->name(), zone_type_id( "CONSTRUCTION_BLUEPRINT" ), camp.get_owner(),
                 false, true, here.get_abs( run.first ), here.get_abs( run.second ),
                 make_shared_fast<blueprint_options>( con.post_terrain, con.group, con.id ), true );
    }
    mgr.cache_data();
    const bool saved = mgr.save_zones();
    state.feedback = saved ? _( "Blueprints designated. Enable construction in Work and supply materials." ) :
                     _( "Blueprints designated in memory; zone save failed." );
    state.clear_draft();
    return true;
}

inline void draw_planner_map( basecamp &camp, planner_state &state, brush mode,
                              bool drawing, const construction *con, bool zone_draft = false )
{
    map &here = get_map();
    if( !state.center ) {
        state.center = get_avatar().pos_abs();
    }
    if( ImGui::Button( _( "Center on player" ) ) ) {
        state.center = get_avatar().pos_abs();
        state.clear_draft();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth( 110 );
    if( ImGui::SliderInt( _( "Tile size" ), &state.zoom, 16, 48 ) ) {
        state.anchor.reset();
    }
    ImGui::SameLine();
    ImGui::Checkbox( _( "Zones" ), &state.show_zones );
    ImGui::SameLine();
    ImGui::SetNextItemWidth( 105 );
    ImGui::SliderInt( _( "Opacity" ), &state.opacity, 15, 155 );
    ImGui::SameLine();
    ImGui::Text( "Z: %d", state.center->z() );
    ImGui::SameLine();
    if( ImGui::SmallButton( "Z+" ) && state.center->z() < OVERMAP_HEIGHT ) {
        ++state.center->z();
        state.clear_draft();
    }
    ImGui::SameLine();
    if( ImGui::SmallButton( "Z-" ) && state.center->z() > -OVERMAP_DEPTH ) {
        --state.center->z();
        state.clear_draft();
    }
    ImGui::TextUnformatted( _( "Left drag: draw / inspect. Right drag: pan. Wheel: zoom." ) );
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 size( std::max( 32.f, available.x ), std::max( 32.f, available.y ) );
    ImGui::InvisibleButton( "##camp_map", size,
                            ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight );
    const bool hovered = ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenBlockedByActiveItem );
    const auto &io = ImGui::GetIO();
    if( ( hovered || ImGui::IsItemActive() ) && ImGui::IsMouseDragging( ImGuiMouseButton_Right ) ) {
        state.pan_x += io.MouseDelta.x;
        state.pan_y += io.MouseDelta.y;
        const int dx = static_cast<int>( state.pan_x / state.zoom );
        const int dy = static_cast<int>( state.pan_y / state.zoom );
        state.center->x() -= dx;
        state.center->y() -= dy;
        state.pan_x -= dx * state.zoom;
        state.pan_y -= dy * state.zoom;
        state.anchor.reset();
    }
    if( hovered && io.MouseWheel != 0 ) {
        state.zoom = std::clamp( state.zoom + ( io.MouseWheel > 0 ? 4 : -4 ), 16, 48 );
    }
    // Keep the camera inside the loaded bubble, even after repeated pans.
    tripoint_bub_ms center = here.get_bub( *state.center );
    const int cols = std::max( 1, static_cast<int>( size.x / state.zoom ) );
    const int rows = std::max( 1, static_cast<int>( size.y / state.zoom ) );
    const tripoint_bub_ms player = get_avatar().pos_bub();
    center.x() = std::clamp( center.x(), player.x() - 60, player.x() + 60 );
    center.y() = std::clamp( center.y(), player.y() - 60, player.y() + 60 );
    *state.center = here.get_abs( center );
    const int x0 = center.x() - cols / 2;
    const int y0 = center.y() - rows / 2;
    state.hover.reset();
    if( hovered ) {
        const int x = static_cast<int>( ( io.MousePos.x - start.x ) / state.zoom );
        const int y = static_cast<int>( ( io.MousePos.y - start.y ) / state.zoom );
        if( x >= 0 && x < cols && y >= 0 && y < rows ) {
            state.hover = tripoint_bub_ms( x0 + x, y0 + y, center.z() );
        }
    }
    if( drawing && ( con || zone_draft ) && state.hover && ImGui::IsMouseClicked( ImGuiMouseButton_Left ) ) {
        state.anchor = state.hover;
    }
    std::vector<tripoint_bub_ms> preview;
    if( drawing && ( con || zone_draft ) && state.hover ) {
        if( state.paste_armed && !state.clipboard.empty() ) {
            const auto origin = state.clipboard.front();
            for( const auto &p : state.clipboard ) {
                preview.emplace_back( state.hover->x() + p.x() - origin.x(),
                                      state.hover->y() + p.y() - origin.y(), state.hover->z() );
            }
        } else {
            preview = footprint( state.anchor.value_or( *state.hover ), *state.hover, mode );
        }
    }
    if( state.anchor && ImGui::IsMouseReleased( ImGuiMouseButton_Left ) ) {
        if( state.hover ) {
            state.replace_draft( preview );
            state.paste_armed = false;
        }
        state.anchor.reset();
    }
    ImDrawList &draw = *ImGui::GetWindowDrawList();
    draw.PushClipRect( start, ImVec2( start.x + size.x, start.y + size.y ), true );
    draw.AddRectFilled( start, ImVec2( start.x + size.x, start.y + size.y ), IM_COL32( 10, 10, 10, 255 ) );
    const auto rect = [&]( int x, int y ) {
        return ImVec2( start.x + ( x - x0 ) * state.zoom, start.y + ( y - y0 ) * state.zoom );
    };
    for( int y = y0; y < y0 + rows; ++y ) {
        for( int x = x0; x < x0 + cols; ++x ) {
            const tripoint_bub_ms p( x, y, center.z() );
            const ImVec2 lo = rect( x, y );
            const ImVec2 hi( lo.x + state.zoom, lo.y + state.zoom );
            if( !here.inbounds( p ) ) {
                continue;
            }
            const bool seen = get_avatar().sees( here, p );
            const memorized_tile &mt = get_avatar().get_memorized_tile( here.get_abs( p ) );
            const std::string terrain = seen ? here.ter( p ).id().str() : mt.get_ter_id();
            const std::string furniture = seen ? here.furn( p ).id().str() : mt.get_dec_id();
            if( terrain.empty() ) {
                continue;
            }
            draw.AddRectFilled( lo, hi, IM_COL32( 42, 46, 39, 255 ) );
            const unsigned tint = seen ? IM_COL32_WHITE : IM_COL32( 135, 135, 135, 255 );
            bool drawn = false;
#ifdef TILES
            if( closetilecontext && closetilecontext->is_valid() ) {
                const unsigned seed = static_cast<unsigned>( x ) * 73856093u ^
                                      static_cast<unsigned>( y ) * 19349663u;
                drawn = closetilecontext->draw_planner_tile( terrain, TILE_CATEGORY::TERRAIN,
                        draw, lo, hi, mt.get_ter_subtile(), mt.get_ter_rotation(), seed, tint );
                if( !furniture.empty() && furniture != "f_null" ) {
                    closetilecontext->draw_planner_tile( furniture, TILE_CATEGORY::FURNITURE,
                            draw, lo, hi, mt.get_dec_subtile(), mt.get_dec_rotation(), seed, tint );
                }
            }
#endif
            if( !drawn ) {
                draw.AddText( lo, tint, seen && here.impassable( p ) ? "#" : "." );
            }
            draw.AddRect( lo, hi, IM_COL32( 120, 120, 120, 35 ) );
        }
    }
    const auto zones = zone_manager::get_manager().get_zones( camp.get_owner() );
    if( state.show_zones ) {
        for( const auto &ref : zones ) {
            const zone_data &z = ref.get();
            const auto a = here.get_bub( z.get_start_point() );
            const auto b = here.get_bub( z.get_end_point() );
            if( a.z() > center.z() || b.z() < center.z() || state.hidden.count( z.get_type() ) ||
                b.x() < x0 || a.x() >= x0 + cols || b.y() < y0 || a.y() >= y0 + rows ) {
                continue;
            }
            const ImVec2 lo = rect( std::max( a.x(), x0 ), std::max( a.y(), y0 ) );
            const ImVec2 hi = rect( std::min( b.x() + 1, x0 + cols ), std::min( b.y() + 1, y0 + rows ) );
            draw.AddRectFilled( lo, hi, zone_color( z.get_type(), z.get_enabled() ? state.opacity : 25 ) );
            draw.AddRect( lo, hi, zone_color( z.get_type(), 230 ), 0.f, 0, 2.f );
        }
    }
    for( const auto &n : camp.get_npcs_assigned() ) {
        if( n && n->is_active() && n->posz() == center.z() &&
            get_avatar().sees( here, *n ) ) {
            const ImVec2 pos = rect( n->pos_bub().x(), n->pos_bub().y() );
            draw.AddCircleFilled( ImVec2( pos.x + state.zoom / 2.f, pos.y + state.zoom / 2.f ),
                                  state.zoom / 4.f, IM_COL32( 120, 220, 180, 255 ) );
        }
    }
    const auto draw_preview = [&]( const std::vector<tripoint_bub_ms> &tiles, int alpha ) {
        for( const auto &p : tiles ) {
            if( p.z() != center.z() || p.x() < x0 || p.x() >= x0 + cols || p.y() < y0 || p.y() >= y0 + rows ) {
                continue;
            }
            const ImVec2 lo = rect( p.x(), p.y() );
            const ImVec2 hi( lo.x + state.zoom, lo.y + state.zoom );
            const bool valid = plan_tile_valid( camp, p, !zone_draft );
#ifdef TILES
            if( valid && con && closetilecontext && !con->post_terrain.empty() ) {
                closetilecontext->draw_planner_tile( con->post_terrain,
                        con->post_is_furniture ? TILE_CATEGORY::FURNITURE : TILE_CATEGORY::TERRAIN,
                        draw, lo, hi, -1, 0, 0, IM_COL32( 255, 255, 255, 180 ) );
            }
#endif
            draw.AddRectFilled( lo, hi, valid ? IM_COL32( 65, 150, 235, alpha ) :
                                IM_COL32( 235, 55, 55, alpha ) );
            draw.AddRect( lo, hi, valid ? IM_COL32( 130, 195, 255, 240 ) : IM_COL32( 255, 100, 100, 240 ) );
        }
    };
    draw_preview( state.pending, 100 );
    draw_preview( preview, 74 );
    draw.PopClipRect();
    if( state.hover && here.inbounds( *state.hover ) ) {
        ImGui::BeginTooltip();
        if( known_tile( here, *state.hover ) ) {
            ImGui::Text( "%s", state.hover->to_string().c_str() );
        }
        for( const auto &ref : zones ) {
            if( ref.get().has_inside( here.get_abs( *state.hover ) ) ) {
                ImGui::TextUnformatted( ref.get().get_name().c_str() );
            }
        }
        if( drawing && ( con || zone_draft ) ) {
            ImGui::TextUnformatted( plan_tile_valid( camp, *state.hover, !zone_draft ) ? _( "Designatable" ) :
                                    _( "Blocked, unknown or outside camp" ) );
        }
        ImGui::EndTooltip();
    }
}
} // namespace immersion_camp
#endif
