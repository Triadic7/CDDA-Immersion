#pragma once
#ifndef CATA_SRC_IMMERSION_UI_H
#define CATA_SRC_IMMERSION_UI_H

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <imgui/imgui.h>

#include "bodypart.h"
#include "body_part_set.h"
#include "cata_imgui.h"
#include "cata_path.h"
#include "cata_utility.h"
#include "color.h"
#include "flexbuffer_json.h"
#include "item.h"
#include "item_category.h"
#include "itype.h"
#include "options.h"
#include "path_info.h"
#include "translations.h"

namespace immersion_ui
{
// Shared accents preserve black backgrounds and native category/status colors.
inline ImVec4 accent()
{
    const std::string theme = get_option<std::string>( "IMM_UI_THEME" );
    if( theme == "custom" ) {
        return ImVec4( get_option<int>( "IMM_UI_RED" ) / 255.f,
                       get_option<int>( "IMM_UI_GREEN" ) / 255.f,
                       get_option<int>( "IMM_UI_BLUE" ) / 255.f, 1 );
    }
    if( theme == "charcoal" ) { return ImVec4( .27f, .27f, .27f, 1 ); }
    if( theme == "forest" ) { return ImVec4( .13f, .32f, .18f, 1 ); }
    if( theme == "amber" ) { return ImVec4( .43f, .27f, .09f, 1 ); }
    if( theme == "slate" ) { return ImVec4( .20f, .30f, .37f, 1 ); }
    if( theme == "purple" ) { return ImVec4( .34f, .16f, .40f, 1 ); }
    return ImVec4( .13f, .16f, .40f, 1 );
}

class accent_scope
{
    public:
        accent_scope() {
            const ImVec4 base = accent();
            const ImVec4 hover( std::min( base.x + .12f, 1.f ),
                                std::min( base.y + .12f, 1.f ),
                                std::min( base.z + .12f, 1.f ), 1 );
            ImGui::PushStyleColor( ImGuiCol_Button, base );
            ImGui::PushStyleColor( ImGuiCol_ButtonHovered, hover );
            ImGui::PushStyleColor( ImGuiCol_ButtonActive, hover );
            ImGui::PushStyleColor( ImGuiCol_Header, base );
            ImGui::PushStyleColor( ImGuiCol_HeaderHovered, hover );
            ImGui::PushStyleColor( ImGuiCol_HeaderActive, hover );
            ImGui::PushStyleColor( ImGuiCol_FrameBgHovered, base );
            ImGui::PushStyleColor( ImGuiCol_FrameBgActive, hover );
            ImGui::PushStyleColor( ImGuiCol_CheckMark, hover );
        }
        ~accent_scope() {
            ImGui::PopStyleColor( 9 );
        }
        accent_scope( const accent_scope & ) = delete;
        accent_scope &operator=( const accent_scope & ) = delete;
};

// One palette for both menus. Unknown categories retain the player's native color.
inline nc_color item_color( const item &it, const nc_color &fallback )
{
    if( !get_option<bool>( "IMM_CATEGORY_COLORS" ) ) {
        return fallback;
    }
    static const std::map<std::string, std::string> palette = [] {
        std::map<std::string, std::string> result;
        read_from_file_optional_json( PATH_INFO::datadir_path() / "raw" / "immersion_ui_palette.json",
        [&]( const JsonValue & value ) {
            value.read( result );
        } );
        return result;
    }();
    std::string cat = it.get_category_shallow().id.str();
    if( it.is_medication() || it.is_medical_tool() ) {
        cat = "medical";
    } else if( it.is_gun() ) {
        cat = "guns";
    } else if( it.is_magazine() || it.is_ammo() ) {
        cat = "ammo";
    } else if( it.get_comestible() && it.get_comestible()->comesttype == "DRINK" ) {
        cat = "drink";
    } else if( it.is_book() ) {
        cat = "books";
    }
    const auto found = palette.find( cat );
    return found == palette.end() ? fallback : color_from_string( found->second );
}

// Dotted tree connectors are drawn in screen space, not added to translated names.
inline void dotted_line( ImDrawList *draw, ImVec2 a, ImVec2 b )
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float distance = std::sqrt( dx * dx + dy * dy );
    for( float d = 0; d < distance; d += 4.f ) {
        const float t = d / distance;
        draw->AddCircleFilled( ImVec2( a.x + dx * t, a.y + dy * t ), 0.75f,
                               IM_COL32( 210, 210, 210, 190 ), 4 );
    }
}

// Compact coverage codes retain actual modded bodypart names in the tooltip.
inline std::string coverage_codes( const item &it )
{
    if( !it.is_armor() ) {
        return {};
    }
    std::set<std::string> codes;
    for( const bodypart_str_id &bp : it.get_covered_body_parts() ) {
        const std::string id = bp.str();
        if( id.find( "eye" ) != std::string::npos ) {
            codes.insert( "E" );
        } else if( id.find( "mouth" ) != std::string::npos ) {
            codes.insert( "M" );
        } else if( id.find( "head" ) != std::string::npos ) {
            codes.insert( "H" );
        } else if( id.find( "torso" ) != std::string::npos ) {
            codes.insert( "T" );
        } else if( id.find( "arm" ) != std::string::npos ) {
            codes.insert( "A" );
        } else if( id.find( "hand" ) != std::string::npos ) {
            codes.insert( "G" );
        } else if( id.find( "leg" ) != std::string::npos ) {
            codes.insert( "L" );
        } else if( id.find( "foot" ) != std::string::npos ) {
            codes.insert( "F" );
        } else {
            codes.insert( "?" );
        }
    }
    std::string result;
    for( const auto &code : codes ) {
        result += code;
    }
    return result;
}

// Small monochrome pictograms follow the covered body parts, not item names.
inline void draw_coverage( ImDrawList *draw, ImVec2 origin, const std::string &codes, float size )
{
    const ImU32 color = IM_COL32( 187, 199, 205, 255 );
    for( char code : codes ) {
        const auto pt = [&]( float x, float y ) {
            return ImVec2( origin.x + x * size, origin.y + y * size );
        };
        const auto line = [&]( float x, float y, float a, float b ) {
            draw->AddLine( pt( x, y ), pt( a, b ), color, 1.5f );
        };
        switch( code ) {
            case 'H': draw->AddCircle( pt( .5f, .43f ), size * .31f, color, 8 ); break;
            case 'T':
                line( .15f, .35f, .36f, .16f ); line( .36f, .16f, .64f, .16f );
                line( .64f, .16f, .85f, .35f ); line( .85f, .35f, .68f, .48f );
                line( .68f, .48f, .68f, .85f ); line( .68f, .85f, .32f, .85f );
                line( .32f, .85f, .32f, .48f ); line( .32f, .48f, .15f, .35f ); break;
            case 'A': line( .25f, .15f, .55f, .5f ); line( .55f, .5f, .82f, .35f ); break;
            case 'G':
                draw->AddRect( pt( .25f, .38f ), pt( .75f, .83f ), color, 1 );
                for( int i = 0; i < 4; ++i ) { line( .27f + i * .15f, .38f, .27f + i * .15f, .12f ); }
                line( .25f, .57f, .08f, .38f ); break;
            case 'L':
                line( .22f, .15f, .78f, .15f ); line( .22f, .15f, .18f, .86f );
                line( .78f, .15f, .82f, .86f ); line( .5f, .40f, .42f, .86f );
                line( .5f, .40f, .58f, .86f ); break;
            case 'F':
                line( .25f, .18f, .25f, .72f ); line( .25f, .72f, .82f, .72f );
                line( .82f, .72f, .82f, .53f ); line( .82f, .53f, .45f, .53f ); break;
            case 'E':
                draw->AddCircle( pt( .27f, .48f ), size * .19f, color, 6 );
                draw->AddCircle( pt( .72f, .48f ), size * .19f, color, 6 );
                line( .45f, .48f, .55f, .48f ); break;
            case 'M':
                draw->AddRect( pt( .18f, .3f ), pt( .82f, .70f ), color, 2 ); break;
            default: draw->AddText( origin, color, "?" ); break;
        }
        origin.x += size + 3.f;
    }
}

inline std::string coverage_details( const item &it, const Character &who )
{
    std::string result;
    for( const bodypart_str_id &bp : it.get_covered_body_parts() ) {
        const bodypart_id id = bp.id();
        result += string_format( "%s: %d%%, %s %d\n", body_part_name( id ),
                                 it.get_coverage( id ), _( "encumbrance" ), it.get_encumber( who, id ) );
    }
    for( const layer_level layer : it.get_layer() ) {
        result += item::layer_to_string( layer ) + "\n";
    }
    return result;
}
} // namespace immersion_ui
#endif
