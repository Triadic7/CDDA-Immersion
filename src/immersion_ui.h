#pragma once
#ifndef CATA_SRC_IMMERSION_UI_H
#define CATA_SRC_IMMERSION_UI_H

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <imgui/imgui.h>

#include "bodypart.h"
#include "body_part_set.h"
#include "cata_imgui.h"
#include "cata_utility.h"
#include "color.h"
#include "item.h"
#include "immersion_ui_palette.h"
#include "immersion_ui_studio_runtime.h"
#include "item_category.h"
#include "itype.h"
#include "options.h"
#include "translations.h"

namespace immersion_ui
{
// Shared accents preserve black backgrounds and native category/status colors.
inline ImVec4 accent()
{
    if( immersion_studio::active_layout ) {
        if( const auto rgb = immersion_studio::active_layout->color( "accent" ) ) {
            return immersion_studio::accent( *rgb );
        }
    }
    const std::string theme = get_option<std::string>( "IMM_UI_THEME" );
    if( theme == "custom" ) {
        ImVec4 custom( get_option<int>( "IMM_UI_RED" ) / 255.f,
                       get_option<int>( "IMM_UI_GREEN" ) / 255.f,
                       get_option<int>( "IMM_UI_BLUE" ) / 255.f, 1 );
        const float brightest = std::max( { custom.x, custom.y, custom.z } );
        if( brightest > .45f ) {
            const float scale = .45f / brightest;
            custom.x *= scale;
            custom.y *= scale;
            custom.z *= scale;
        }
        return custom;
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

// Category colors are RGB (not the limited native terminal-color names).
inline const category_style &style_for( const item &it )
{
    const std::string cat = it.get_category_shallow().id.str();
    if( cat == "corpses" || it.is_corpse() ) {
        return category_styles[11];
    }
    if( it.is_medication() || it.is_medical_tool() || cat == "drugs" || cat == "medical" ) {
        return category_styles[3];
    }
    if( it.is_gun() || cat == "guns" || cat == "weapons" ) {
        return category_styles[1];
    }
    if( it.is_magazine() || it.is_ammo() || cat == "ammo" || cat == "magazines" ||
        cat == "tool_magazine" ) {
        return category_styles[2];
    }
    if( it.get_comestible() && it.get_comestible()->comesttype == "DRINK" ) {
        return category_styles[5];
    }
    if( cat == "food" ) {
        return category_styles[4];
    }
    if( cat == "container" ) {
        return category_styles[7];
    }
    if( cat == "clothing" || cat == "armor" || cat == "exosuit" || it.is_armor() ) {
        return category_styles[0];
    }
    if( it.is_book() || cat == "books" || cat == "manuals" || cat == "ma_manuals" || cat == "maps" ) {
        return category_styles[9];
    }
    if( cat == "software" || cat == "e_files" || cat == "bionics" || cat == "electronics" ||
        it.has_flag( flag_id( "ELECTRONIC" ) ) ) {
        return category_styles[8];
    }
    if( cat == "tools" ) {
        return category_styles[6];
    }
    if( cat == "spare_parts" || cat == "veh_parts" || cat == "chems" || cat == "mods" ) {
        return category_styles[10];
    }
    return category_styles[12];
}

inline ImVec4 category_color( const category_style &style )
{
    if( immersion_studio::active_layout ) {
        for( std::size_t i = 0; i < immersion_studio::categories().size(); ++i ) {
            if( std::string( style.option ) == category_styles[i].option ) {
                if( const auto rgb = immersion_studio::active_layout->color(
                            "color_" + immersion_studio::categories()[i] ) ) {
                    return immersion_studio::color( *rgb );
                }
            }
        }
    }
    return parse_rgb( get_option<std::string>( style.option ) ).value_or(
               *parse_rgb( style.rgb ) );
}

// Only the normal text color changes; colored damage/status segments remain native.
inline void draw_item_text( const std::string &name, const item &it, nc_color fallback,
                           bool highlighted = false, bool hovered = false )
{
    if( !get_option<bool>( "IMM_CATEGORY_COLORS" ) ) {
        cataimgui::draw_colored_text( name, fallback );
        return;
    }
    const float background = hovered ? luminance( ImGui::GetStyleColorVec4( ImGuiCol_HeaderHovered ) ) :
                             highlighted ? luminance( ImGui::GetStyleColorVec4( ImGuiCol_Header ) ) :
                             luminance( ImGui::GetStyleColorVec4( ImGuiCol_ChildBg ) );
    ImGui::PushStyleColor( ImGuiCol_Text, readable_color( category_color( style_for( it ) ), background ) );
    cataimgui::draw_colored_text( name );
    ImGui::PopStyleColor();
}

// Called only from a collapsed-by-default Options popup in the two menus.
inline void appearance_controls()
{
    if( immersion_studio::active_layout && !immersion_studio::active_layout->colors.empty() ) {
        ImGui::TextWrapped( "%s", _( "UI Studio color overrides take precedence over these settings." ) );
    }
    const char *themes[] = { "blue", "charcoal", "forest", "amber", "slate", "purple", "custom" };
    const char *labels[] = { _( "Classic blue" ), _( "Charcoal / gray" ), _( "Forest" ), _( "Amber" ),
                             _( "Slate" ), _( "Purple" ), _( "Custom RGB" ) };
    const std::string active = get_option<std::string>( "IMM_UI_THEME" );
    int selected = 0;
    for( int i = 0; i < 7; ++i ) {
        if( active == themes[i] ) {
            selected = i;
        }
    }
    bool changed = false;
    if( ImGui::Combo( _( "Theme" ), &selected, labels, 7 ) ) {
        get_options().get_option( "IMM_UI_THEME" ).setValue( std::string( themes[selected] ) );
        changed = true;
    }
    if( selected == 6 ) {
        int rgb[] = { get_option<int>( "IMM_UI_RED" ), get_option<int>( "IMM_UI_GREEN" ),
                      get_option<int>( "IMM_UI_BLUE" ) };
        if( ImGui::SliderInt3( _( "Accent RGB" ), rgb, 0, 255 ) ) {
            get_options().get_option( "IMM_UI_RED" ).setValue( rgb[0] );
            get_options().get_option( "IMM_UI_GREEN" ).setValue( rgb[1] );
            get_options().get_option( "IMM_UI_BLUE" ).setValue( rgb[2] );
            changed = true;
        }
        if( ImGui::IsItemHovered() ) {
            ImGui::SetTooltip( "%s", _( "Bright accents are dimmed to keep text legible." ) );
        }
    }
    bool enabled = get_option<bool>( "IMM_CATEGORY_COLORS" );
    if( ImGui::Checkbox( _( "Colored item names" ), &enabled ) ) {
        get_options().get_option( "IMM_CATEGORY_COLORS" ).setValue( std::string( enabled ? "true" : "false" ) );
        changed = true;
    }
    if( ImGui::TreeNode( _( "Item category colors" ) ) ) {
        for( const auto &style : category_styles ) {
            ImGui::PushID( style.option );
            const ImVec4 color = category_color( style );
            float rgb[] = { color.x, color.y, color.z };
            if( ImGui::ColorEdit3( "##rgb", rgb, ImGuiColorEditFlags_NoInputs ) ) {
                get_options().get_option( style.option ).setValue( rgb_string( rgb ) );
                changed = true;
            }
            ImGui::SameLine();
            ImGui::TextColored( readable_color( category_color( style ) ), "%s", _( style.label ) );
            if( luminance( category_color( style ) ) < .30f && ImGui::IsItemHovered() ) {
                ImGui::SetTooltip( "%s", _( "This color is dark; displayed text is automatically lightened." ) );
            }
            ImGui::PopID();
        }
        if( ImGui::Button( _( "Reset category colors" ) ) ) {
            for( const auto &style : category_styles ) {
                get_options().get_option( style.option ).setValue( std::string( style.rgb ) );
            }
            changed = true;
        }
        ImGui::TreePop();
    }
    if( changed ) {
        get_options().save();
    }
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
                               IM_COL32( 145, 145, 145, 170 ), 4 );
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
