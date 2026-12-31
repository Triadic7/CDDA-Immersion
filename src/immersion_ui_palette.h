#pragma once
#ifndef CATA_SRC_IMMERSION_UI_PALETTE_H
#define CATA_SRC_IMMERSION_UI_PALETTE_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <imgui/imgui.h>

#include "translations.h"

namespace immersion_ui
{
// Shared readable defaults for the black inventory/crafting background.
struct category_style {
    const char *option;
    const char *label;
    const char *rgb;
};

inline constexpr category_style category_styles[] = {
    { "IMM_UI_COLOR_CLOTHING", translate_marker( "Clothing" ), "A9BCFF" },
    { "IMM_UI_COLOR_WEAPONS", translate_marker( "Weapons" ), "FFAAAA" },
    { "IMM_UI_COLOR_AMMO", translate_marker( "Ammunition" ), "FFD18A" },
    { "IMM_UI_COLOR_MEDICAL", translate_marker( "Medical" ), "A0E6B5" },
    { "IMM_UI_COLOR_FOOD", translate_marker( "Food" ), "E5D69A" },
    { "IMM_UI_COLOR_DRINK", translate_marker( "Drinks" ), "A1DDEB" },
    { "IMM_UI_COLOR_TOOLS", translate_marker( "Tools" ), "E8C3A0" },
    { "IMM_UI_COLOR_CONTAINERS", translate_marker( "Containers" ), "D2B5F5" },
    { "IMM_UI_COLOR_ELECTRONICS", translate_marker( "Electronics" ), "9FCBF5" },
    { "IMM_UI_COLOR_BOOKS", translate_marker( "Books" ), "E8B7D6" },
    { "IMM_UI_COLOR_MATERIALS", translate_marker( "Materials" ), "C5CCD2" },
    { "IMM_UI_COLOR_CORPSES", translate_marker( "Corpses" ), "E6E69A" },
    { "IMM_UI_COLOR_MISC", translate_marker( "Miscellaneous" ), "E0E0E0" }
};
inline std::optional<ImVec4> parse_rgb( const std::string &rgb )
{
    if( rgb.size() != 6 || rgb.find_first_not_of( "0123456789abcdefABCDEF" ) != std::string::npos ) {
        return std::nullopt;
    }
    const unsigned long value = std::stoul( rgb, nullptr, 16 );
    return ImVec4( ( ( value >> 16 ) & 255 ) / 255.f, ( ( value >> 8 ) & 255 ) / 255.f,
                   ( value & 255 ) / 255.f, 1.f );
}

inline std::string rgb_string( const float *rgb )
{
    char value[7];
    std::snprintf( value, sizeof( value ), "%02X%02X%02X",
                   static_cast<unsigned>( std::lround( std::clamp( rgb[0], 0.f, 1.f ) * 255 ) ),
                   static_cast<unsigned>( std::lround( std::clamp( rgb[1], 0.f, 1.f ) * 255 ) ),
                   static_cast<unsigned>( std::lround( std::clamp( rgb[2], 0.f, 1.f ) * 255 ) ) );
    return value;
}

inline float luminance( const ImVec4 &color )
{
    const auto linear = []( float c ) {
        return c <= .04045f ? c / 12.92f : std::pow( ( c + .055f ) / 1.055f, 2.4f );
    };
    return .2126f * linear( color.x ) + .7152f * linear( color.y ) + .0722f * linear( color.z );
}

// Keep very dark custom colors legible on the black background without discarding hue.
inline ImVec4 readable_color( ImVec4 color, float background_luminance = 0.f )
{
    const float minimum = std::clamp( 4.5f * ( background_luminance + .05f ) - .05f, .30f, .99f );
    while( luminance( color ) < minimum ) {
        color.x += ( 1.f - color.x ) * .15f;
        color.y += ( 1.f - color.y ) * .15f;
        color.z += ( 1.f - color.z ) * .15f;
    }
    return color;
}

} // namespace immersion_ui
#endif
