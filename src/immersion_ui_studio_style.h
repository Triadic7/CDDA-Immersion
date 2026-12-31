#pragma once
#ifndef CATA_SRC_IMMERSION_UI_STUDIO_STYLE_H
#define CATA_SRC_IMMERSION_UI_STUDIO_STYLE_H
#include "immersion_ui_studio_layout.h"
#include <imgui/imgui.h>

namespace immersion_studio
{
inline ImVec4 color( std::uint32_t rgb )
{
    return { ( ( rgb >> 16 ) & 255 ) / 255.f, ( ( rgb >> 8 ) & 255 ) / 255.f,
             ( rgb & 255 ) / 255.f, 1.f };
}
inline ImVec4 accent( std::uint32_t rgb )
{
    ImVec4 v = color( rgb );
    const float peak = std::max( { v.x, v.y, v.z } );
    if( peak > .45f ) {
        v.x *= .45f / peak;
        v.y *= .45f / peak;
        v.z *= .45f / peak;
    }
    return v;
}
inline ImVec4 lighter( ImVec4 base )
{
    return { std::min( base.x + .12f, 1.f ), std::min( base.y + .12f, 1.f ),
             std::min( base.z + .12f, 1.f ), 1.f };
}
inline float luminance( ImVec4 v )
{
    const auto linear = []( float c ) { return c <= .04045f ? c / 12.92f :
                                                std::pow( ( c + .055f ) / 1.055f, 2.4f ); };
    return .2126f * linear( v.x ) + .7152f * linear( v.y ) + .0722f * linear( v.z );
}
inline ImVec4 readable( ImVec4 text, ImVec4 background )
{
    const float minimum = std::clamp( 4.5f * ( luminance( background ) + .05f ) - .05f, .30f, .99f );
    while( luminance( text ) < minimum ) {
        text.x += ( 1.f - text.x ) * .15f;
        text.y += ( 1.f - text.y ) * .15f;
        text.z += ( 1.f - text.z ) * .15f;
    }
    return text;
}
struct rectangle {
    float x, y, w, h;
};
inline rectangle bounds( const layout &value, ImVec2 screen, float width, float height )
{
    const float w = screen.x * static_cast<float>( value.number( "width", width ) ) / 100.f;
    const float h = screen.y * static_cast<float>( value.number( "height", height ) ) / 100.f;
    return { ( screen.x - w ) / 2, ( screen.y - h ) / 2, w, h };
}
// Shared styling for the live game and native preview. Overrides are scoped;
// omitted values inherit the game's current theme and preferences.
class style_scope
{
    int colors = 0;
    int vars = 0;
    void push( ImGuiCol key, ImVec4 value ) {
        ImGui::PushStyleColor( key, value );
        ++colors;
    }
    void color_if( const layout &value, const char *name, ImGuiCol index ) {
        if( const auto rgb = value.color( name ) ) {
            push( index, color( *rgb ) );
        }
    }
    void var( const layout &value, const char *name, ImGuiStyleVar index, bool pair ) {
        if( value.numbers.count( name ) ) {
            const float n = static_cast<float>( value.numbers.at( name ) );
            if( pair ) {
                ImGui::PushStyleVar( index, ImVec2( n, n ) );
            } else {
                ImGui::PushStyleVar( index, n );
            }
            ++vars;
        }
    }
    public:
    explicit style_scope( const layout &value ) {
        color_if( value, "background", ImGuiCol_WindowBg );
        color_if( value, "panel_background", ImGuiCol_ChildBg );
        color_if( value, "border", ImGuiCol_Border );
        if( const auto rgb = value.color( "text" ) ) {
            const ImVec4 window = ImGui::GetStyleColorVec4( ImGuiCol_WindowBg );
            const ImVec4 panel = ImGui::GetStyleColorVec4( ImGuiCol_ChildBg );
            push( ImGuiCol_Text, readable( color( *rgb ),
                  luminance( window ) > luminance( panel ) ? window : panel ) );
        }
        if( const auto rgb = value.color( "accent" ) ) {
            const ImVec4 base = accent( *rgb );
            const ImVec4 hover = lighter( base );
            push( ImGuiCol_Button, base );
            push( ImGuiCol_ButtonHovered, hover );
            push( ImGuiCol_ButtonActive, hover );
            push( ImGuiCol_Header, base );
            push( ImGuiCol_HeaderHovered, hover );
            push( ImGuiCol_HeaderActive, hover );
            push( ImGuiCol_FrameBgHovered, base );
            push( ImGuiCol_FrameBgActive, hover );
            push( ImGuiCol_CheckMark, hover );
        }
        var( value, "padding", ImGuiStyleVar_WindowPadding, true );
        var( value, "spacing", ImGuiStyleVar_ItemSpacing, true );
        var( value, "frame_padding", ImGuiStyleVar_FramePadding, true );
        var( value, "rounding", ImGuiStyleVar_WindowRounding, false );
        var( value, "rounding", ImGuiStyleVar_ChildRounding, false );
        var( value, "rounding", ImGuiStyleVar_FrameRounding, false );
    }
    ~style_scope() {
        ImGui::PopStyleVar( vars );
        ImGui::PopStyleColor( colors );
    }
    style_scope( const style_scope & ) = delete;
    style_scope &operator=( const style_scope & ) = delete;
};

inline void font( const layout &value )
{
    ImGui::SetWindowFontScale( static_cast<float>( value.number( "font_scale", 1.0 ) ) );
}
inline float row_height( const layout &value, float font_height, float fallback )
{
    return font_height * static_cast<float>( value.number( "row_scale", fallback ) );
}
} // namespace immersion_studio
#endif
