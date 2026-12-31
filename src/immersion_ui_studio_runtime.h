#pragma once
#ifndef CATA_SRC_IMMERSION_UI_STUDIO_RUNTIME_H
#define CATA_SRC_IMMERSION_UI_STUDIO_RUNTIME_H
#include <chrono>
#include "cata_imgui.h"
#include "immersion_ui_studio_style.h"
#include "path_info.h"

namespace immersion_studio
{
// Last-good cache survives menu closure. Invalid edits never replace it.
struct cached_layout {
    layout value;
    std::filesystem::file_time_type stamp{};
    std::uintmax_t bytes = 0;
    bool observed = false;
    bool exists = false;
    std::string error;
    std::uint64_t generation = 0;
};
inline cached_layout &cached( const std::string &menu )
{
    static std::map<std::string, cached_layout> cache;
    auto [it, inserted] = cache.try_emplace( menu );
    if( inserted ) {
        it->second.value = defaults( menu );
    }
    return it->second;
}
inline bool reload( const std::string &menu )
{
    cached_layout &state = cached( menu );
    const auto file = ( PATH_INFO::config_dir_path() / "ui" / ( menu + ".json" ) ).get_unrelative_path();
    std::error_code ec;
    const bool exists = std::filesystem::exists( file, ec );
    if( ec ) {
        state.error = "Cannot check layout file";
        return false;
    }
    if( !exists ) {
        if( state.observed && !state.exists ) {
            return false;
        }
        state.observed = true;
        state.exists = false;
        state.error.clear();
        state.value = defaults( menu );
        ++state.generation;
        return true;
    }
    const auto stamp = std::filesystem::last_write_time( file, ec );
    if( ec ) {
        return false;
    }
    const auto bytes = std::filesystem::file_size( file, ec );
    if( ec ) {
        return false;
    }
    if( state.observed && state.exists && state.stamp == stamp && state.bytes == bytes ) {
        return false;
    }
    state.observed = true;
    state.exists = true;
    state.stamp = stamp;
    state.bytes = bytes;
    const auto parsed = load( file, state.error );
    if( !parsed || parsed->menu != menu ) {
        if( parsed ) {
            state.error = "Layout menu does not match filename";
        }
        return false;
    }
    state.value = *parsed;
    ++state.generation;
    return true;
}

// Current overrides are scoped to one native window, never to nested classic
// menus or the whole game. A reload is deferred during selection/drag/popups.
inline const layout *active_layout = nullptr;
class active_scope
{
    const layout *previous;
    public:
    explicit active_scope( const layout &value ) : previous( active_layout ) {
        active_layout = &value;
    }
    ~active_scope() {
        active_layout = previous;
    }
};

class window : public cataimgui::window
{
    std::string menu_id;
    std::chrono::steady_clock::time_point next_check{};
    std::uint64_t applied_generation = 0;
    protected:
    window( const std::string &menu, const std::string &name, int flags ) :
        cataimgui::window( name, flags ), menu_id( menu ) {
        reload( menu_id );
        applied_generation = cached( menu_id ).generation;
    }
    const layout &studio() const {
        return cached( menu_id ).value;
    }
    cataimgui::bounds studio_bounds( float width, float height ) const {
        const rectangle r = bounds( studio(), ImGui::GetMainViewport()->Size, width, height );
        return { r.x, r.y, r.w, r.h };
    }
    std::string studio_table_id( const std::string &id ) const {
        return studio().order.empty() && studio().weights.empty() ? id :
               id + "##studio_" + std::to_string( applied_generation );
    }
    void studio_font() const {
        font( studio() );
    }
    void studio_status() const {
        const auto &error = cached( menu_id ).error;
        if( !error.empty() ) {
            ImGui::TextWrapped( "UI Studio: %s", error.c_str() );
        }
    }
    public:
    void draw() override {
        const auto now = std::chrono::steady_clock::now();
        if( now >= next_check && !ImGui::IsAnyItemActive() &&
            !ImGui::IsMouseDown( ImGuiMouseButton_Left ) &&
            !ImGui::IsMouseDown( ImGuiMouseButton_Right ) &&
            !ImGui::IsPopupOpen( static_cast<const char *>( nullptr ), ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel ) ) {
            next_check = now + std::chrono::seconds( 1 );
            reload( menu_id );
            if( applied_generation != cached( menu_id ).generation ) {
                applied_generation = cached( menu_id ).generation;
                mark_resized();
            }
        }
        const active_scope current( studio() );
        const style_scope style( studio() );
        cataimgui::window::draw();
    }
};
} // namespace immersion_studio
#endif
