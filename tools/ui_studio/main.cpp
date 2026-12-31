#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <imgui/imgui_impl_sdl2.h>
#include <imgui/imgui_impl_sdlrenderer2.h>
#include "preview.h"
#include <iostream>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#endif

using namespace immersion_studio;
namespace fs = std::filesystem;

// Write only validated data; replace atomically within the same directory.
static void save( const layout &value, const fs::path &file )
{
    std::string error;
    if( !validate( value, error ) ) { throw std::runtime_error( error ); }
    if( !file.parent_path().empty() ) { fs::create_directories( file.parent_path() ); }
    fs::path temporary = file;
    temporary += ".tmp." + std::to_string( SDL_GetPerformanceCounter() );
    try {
        std::ofstream out( temporary, std::ios::binary | std::ios::trunc );
        out << serialize( value );
        out.close();
        if( !out ) { throw std::runtime_error( "Cannot write temporary layout" ); }
#ifdef _WIN32
        if( !MoveFileExW( temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) ) {
            throw std::runtime_error( "Cannot atomically replace layout; check file permissions" );
        }
#else
        fs::rename( temporary, file );
#endif
    } catch( ... ) {
        std::error_code ec;
        fs::remove( temporary, ec );
        throw;
    }
}
static layout read( const fs::path &file )
{
    std::string error;
    auto value = load( file, error );
    if( !value ) { throw std::runtime_error( error ); }
    return *value;
}
static void init_style()
{
    ImGui::StyleColorsDark();
    auto &s = ImGui::GetStyle();
    s.Colors[ImGuiCol_WindowBg] = ImVec4( .05f, .05f, .05f, 1 );
    s.Colors[ImGuiCol_ChildBg] = ImVec4( 0, 0, 0, 1 );
    s.Colors[ImGuiCol_Button] = ImVec4( .27f, .27f, .27f, 1 );
    s.Colors[ImGuiCol_Header] = s.Colors[ImGuiCol_Button];
    s.WindowRounding = s.ChildRounding = s.FrameRounding = 0;
    ImGui::GetIO().IniFilename = nullptr;
}
static void preview_window( const layout &value, studio_preview::state &preview, ImVec2 origin, ImVec2 size )
{
    style_scope styles( value );
    const float width = value.menu == "npc" ? 80 : value.menu == "camp" ? 91 : 90;
    const float height = value.menu == "npc" ? 76 : 86;
    const auto r = bounds( value, size, width, height );
    ImGui::SetNextWindowPos( ImVec2( origin.x + r.x, origin.y + r.y ) );
    ImGui::SetNextWindowSize( ImVec2( r.w, r.h ) );
    ImGui::Begin( "##preview", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                  ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse );
    if( studio_assets::font ) { ImGui::PushFont( studio_assets::font ); }
    studio_preview::draw( value, preview );
    if( studio_assets::font ) { ImGui::PopFont(); }
    ImGui::End();
}
static void render( const layout &value, const fs::path &file, int w, int h, const std::string &tab = "" )
{
    if( w < 640 || h < 480 || w > 3840 || h > 2160 ) { throw std::runtime_error( "Invalid render size" ); }
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat( 0, w, h, 32, SDL_PIXELFORMAT_ARGB8888 );
    if( !surface ) { throw std::runtime_error( SDL_GetError() ); }
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer( surface );
    if( !renderer ) { SDL_FreeSurface( surface ); throw std::runtime_error( SDL_GetError() ); }
    IMGUI_CHECKVERSION(); ImGui::CreateContext(); init_style();
    studio_assets::init( renderer );
    ImGui::GetIO().DisplaySize = ImVec2( static_cast<float>( w ), static_cast<float>( h ) );
    ImGui::GetIO().DeltaTime = 1.f / 60;
    if( !ImGui_ImplSDLRenderer2_Init( renderer ) ) { throw std::runtime_error( "Cannot initialize renderer" ); }
    studio_preview::state preview;
    if( !tab.empty() ) {
        const auto &names = value.menu == "crafting" ? studio_preview::craft_categories : components( value.menu );
        auto found = std::find( names.begin(), names.end(), tab );
        if( found == names.end() || value.menu == "inventory" ) { throw std::runtime_error( "Invalid preview tab/category" ); }
        if( value.menu == "crafting" ) { preview.craft_category = static_cast<int>( found - names.begin() ); }
        else { preview.tab = static_cast<int>( found - names.begin() ); }
    }
    for( int frame = 0; frame < 3; ++frame ) {
        ImGui_ImplSDLRenderer2_NewFrame(); ImGui::NewFrame();
        preview_window( value, preview, ImVec2( 0, 0 ), ImGui::GetIO().DisplaySize );
        ImGui::Render();
        SDL_SetRenderDrawColor( renderer, 16, 16, 16, 255 ); SDL_RenderClear( renderer );
        ImGui_ImplSDLRenderer2_RenderDrawData( ImGui::GetDrawData(), renderer );
        SDL_RenderPresent( renderer );
    }
    const int result = SDL_SaveBMP( surface, file.string().c_str() );
    studio_assets::shutdown();
    ImGui_ImplSDLRenderer2_Shutdown(); ImGui::DestroyContext();
    SDL_DestroyRenderer( renderer ); SDL_FreeSurface( surface );
    if( result != 0 ) { throw std::runtime_error( SDL_GetError() ); }
}
static void editor( layout &value, const char *key, double fallback, double lo, double hi )
{
    ImGui::PushID( key );
    bool enabled = value.numbers.count( key ) != 0;
    if( ImGui::Checkbox( "##override", &enabled ) ) {
        if( enabled ) { value.numbers[key] = fallback; } else { value.numbers.erase( key ); }
    }
    ImGui::SameLine();
    float n = static_cast<float>( value.number( key, fallback ) );
    ImGui::BeginDisabled( !enabled );
    if( ImGui::SliderFloat( key, &n, static_cast<float>( lo ), static_cast<float>( hi ), "%.2f" ) ) {
        value.numbers[key] = n;
    }
    ImGui::EndDisabled(); ImGui::PopID();
}
static void color_editor( layout &value, const std::string &key, std::uint32_t fallback )
{
    ImGui::PushID( key.c_str() );
    bool enabled = value.colors.count( key ) != 0;
    if( ImGui::Checkbox( "##override", &enabled ) ) {
        if( enabled ) { value.colors[key] = fallback; } else { value.colors.erase( key ); }
    }
    ImGui::SameLine();
    ImVec4 c = color( value.color( key ).value_or( fallback ) );
    float rgb[] = { c.x, c.y, c.z };
    ImGui::BeginDisabled( !enabled );
    if( ImGui::ColorEdit3( key.c_str(), rgb, ImGuiColorEditFlags_NoInputs ) ) {
        const int limit = key == "background" || key == "panel_background" ? 96 : 255;
        std::uint32_t result = 0;
        for( float part : rgb ) {
            result = ( result << 8 ) | static_cast<std::uint32_t>( std::clamp( static_cast<int>( std::round( part * 255 ) ), 0, limit ) );
        }
        value.colors[key] = result;
    }
    ImGui::EndDisabled(); ImGui::PopID();
}
static void reorder( const char *label, std::vector<std::string> &order, const std::vector<std::string> &defaults )
{
    if( defaults.empty() || !ImGui::CollapsingHeader( label ) ) { return; }
    ImGui::PushID( label );
    if( ImGui::Button( "Reset order" ) ) { order.clear(); }
    for( int i = 0; i < static_cast<int>( defaults.size() ); ++i ) {
        const auto &items = order.empty() ? defaults : order;
        const std::string name = items[i];
        ImGui::PushID( i );
        if( ImGui::SmallButton( "Up" ) && i > 0 ) {
            if( order.empty() ) { order = defaults; }
            std::swap( order[i], order[i-1] );
        }
        ImGui::SameLine();
        if( ImGui::SmallButton( "Down" ) && i+1 < static_cast<int>( defaults.size() ) ) {
            if( order.empty() ) { order = defaults; }
            std::swap( order[i], order[i+1] );
        }
        ImGui::SameLine(); ImGui::TextUnformatted( name.c_str() );
        ImGui::PopID();
    }
    ImGui::PopID();
}
static int gui()
{
    if( SDL_Init( SDL_INIT_VIDEO | SDL_INIT_TIMER ) != 0 ) { throw std::runtime_error( SDL_GetError() ); }
    SDL_Window *window = SDL_CreateWindow( "Immersion UI Studio", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          1500, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI );
    if( !window ) { throw std::runtime_error( SDL_GetError() ); }
    SDL_SetWindowMinimumSize( window, 1000, 650 );
    SDL_Renderer *renderer = SDL_CreateRenderer( window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC );
    if( !renderer ) { renderer = SDL_CreateRenderer( window, -1, SDL_RENDERER_SOFTWARE ); }
    if( !renderer ) { throw std::runtime_error( SDL_GetError() ); }
    IMGUI_CHECKVERSION(); ImGui::CreateContext(); init_style();
    studio_assets::init( renderer );
    ImGui_ImplSDL2_InitForSDLRenderer( window, renderer );
    ImGui_ImplSDLRenderer2_Init( renderer );
    layout value = defaults( "inventory" );
    studio_preview::state preview;
    int selected = 0;
    char directory[2048] = "config/ui";
    std::string status = "Choose the game's config/ui folder.";
    const bool assets_present = studio_assets::font && studio_assets::get( "backpack" );
    bool done = false;
    bool full_preview = false;
    while( !done ) {
        SDL_Event event;
        while( SDL_PollEvent( &event ) ) {
            ImGui_ImplSDL2_ProcessEvent( &event );
            if( event.type == SDL_QUIT ) { done = true; }
            if( event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F9 ) {
                full_preview = !full_preview;
            }
        }
        ImGui_ImplSDLRenderer2_NewFrame(); ImGui_ImplSDL2_NewFrame(); ImGui::NewFrame();
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const float side = full_preview ? 0.f : 320.f;
        if( !full_preview ) {
        ImGui::SetNextWindowPos( ImVec2( 0, 0 ) ); ImGui::SetNextWindowSize( ImVec2( side, screen.y ) );
        ImGui::Begin( "Layout editor", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                      ImGuiWindowFlags_NoCollapse );
        const char *names[] = { "Inventory", "Crafting", "NPC", "Camp" };
        if( ImGui::Combo( "Menu", &selected, names, 4 ) ) {
            value = defaults( menus()[selected] ); preview = {};
            status = "Menu selected. Load existing layout or start from defaults.";
        }
        if( ImGui::Button( "Full window preview (F9)" ) ) { full_preview = true; }
        ImGui::InputText( "Config folder", directory, sizeof( directory ) );
        auto file = fs::u8path( directory ) / ( value.menu + ".json" );
        if( ImGui::Button( "Load" ) ) {
            try {
                auto loaded = read( file );
                if( loaded.menu != value.menu ) { throw std::runtime_error( "Wrong menu in layout" ); }
                value = std::move( loaded ); status = "Loaded.";
            } catch( const std::exception &e ) { status = e.what(); }
        }
        ImGui::SameLine();
        if( ImGui::Button( "Apply / save" ) ) {
            try { save( value, file ); status = "Saved. CDDA reloads the layout when idle."; }
            catch( const std::exception &e ) { status = e.what(); }
        }
        ImGui::SameLine();
        if( ImGui::Button( "Reset" ) ) { value = defaults( value.menu ); status = "Defaults staged; apply to save."; }
        ImGui::TextWrapped( "%s", status.c_str() );
        if( !assets_present ) { ImGui::TextWrapped( "Preview assets missing: extract the entire ZIP." ); }
        if( !preview.notice.empty() ) { ImGui::TextWrapped( "%s", preview.notice.c_str() ); }
        ImGui::Separator(); ImGui::TextUnformatted( "Check a field to override the game setting." );
        for( const auto &field : numeric_fields() ) {
            if( field.first == "row_scale" && selected > 1 ) { continue; }
            const double def = field.first == "width" ? ( selected == 2 ? 80 : selected == 3 ? 91 : 90 ) :
                               field.first == "height" ? ( selected == 2 ? 76 : 86 ) :
                               field.first == "font_scale" ? 1 : field.first == "row_scale" ? ( selected == 0 ? 2 : 1.8 ) :
                               field.first == "rounding" ? 0 : 4;
            editor( value, field.first.c_str(), def, field.second.first, field.second.second );
        }
        if( ImGui::CollapsingHeader( "Colors" ) ) {
            color_editor( value, "background", 0x101010 ); color_editor( value, "panel_background", 0 );
            color_editor( value, "accent", 0x454545 ); color_editor( value, "text", 0xDDDDDD );
            color_editor( value, "border", 0x505050 );
            for( int i = 0; i < static_cast<int>( categories().size() ); ++i ) {
                const auto c = studio_preview::item_color( defaults( value.menu ), i );
                color_editor( value, "color_" + categories()[i], ( static_cast<unsigned>( c.x*255 ) << 16 ) |
                              ( static_cast<unsigned>( c.y*255 ) << 8 ) | static_cast<unsigned>( c.z*255 ) );
            }
        }
        if( selected < 2 ) {
            bool enabled = !value.weights.empty();
            if( ImGui::Checkbox( "Override panel weights", &enabled ) ) {
                value.weights = enabled ? std::vector<double>{ 1, 1, 1 } : std::vector<double>{};
            }
            if( enabled ) {
                for( int i = 0; i < 3; ++i ) {
                    float weight = static_cast<float>( value.weights[i] );
                    if( ImGui::SliderFloat( components( value.menu )[i].c_str(), &weight, .65f, 1.6f ) ) { value.weights[i] = weight; }
                }
            }
        }
        reorder( "Component order", value.order, components( value.menu ) );
        reorder( "Toolbar order", value.actions, toolbar( value.menu ) );
        ImGui::End();
        }
        preview_window( value, preview, ImVec2( side, 0 ), ImVec2( screen.x - side, screen.y ) );
        ImGui::Render(); SDL_SetRenderDrawColor( renderer, 22, 22, 22, 255 ); SDL_RenderClear( renderer );
        ImGui_ImplSDLRenderer2_RenderDrawData( ImGui::GetDrawData(), renderer ); SDL_RenderPresent( renderer );
    }
    studio_assets::shutdown();
    ImGui_ImplSDLRenderer2_Shutdown(); ImGui_ImplSDL2_Shutdown(); ImGui::DestroyContext();
    SDL_DestroyRenderer( renderer ); SDL_DestroyWindow( window ); SDL_Quit();
    return 0;
}
int main( int argc, char **argv )
{
    SDL_SetMainReady();
    try {
        if( argc == 1 ) { return gui(); }
        const std::string command = argv[1];
        if( command == "validate" && argc == 3 ) {
            const auto value = read( fs::u8path( argv[2] ) );
            std::cout << "Valid " << value.menu << " layout\n";
        } else if( command == "export" && argc == 4 ) {
            const auto value = read( fs::u8path( argv[2] ) );
            const auto file = fs::u8path( argv[3] ) / ( value.menu + ".json" );
            save( value, file ); std::cout << file.u8string() << '\n';
        } else if( command == "render" && ( argc == 4 || argc == 6 || argc == 7 ) ) {
            const auto value = read( fs::u8path( argv[2] ) );
            render( value, fs::u8path( argv[3] ), argc >= 6 ? std::stoi( argv[4] ) : 1600,
                    argc >= 6 ? std::stoi( argv[5] ) : 900, argc == 7 ? argv[6] : "" );
        } else if( command == "verify-assets" && argc == 2 ) {
            SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat( 0, 64, 64, 32, SDL_PIXELFORMAT_ARGB8888 );
            if( !surface ) { throw std::runtime_error( SDL_GetError() ); }
            SDL_Renderer *renderer = SDL_CreateSoftwareRenderer( surface );
            if( !renderer ) { SDL_FreeSurface( surface ); throw std::runtime_error( SDL_GetError() ); }
            IMGUI_CHECKVERSION(); ImGui::CreateContext(); studio_assets::init( renderer );
            bool valid = studio_assets::font != nullptr;
            studio_preview::state p;
            for( const auto &item : p.items ) { valid = studio_assets::get( item.id ) != nullptr && valid; }
            for( const auto &recipe : studio_preview::recipes ) { valid = studio_assets::get( recipe.id ) != nullptr && valid; }
            studio_assets::shutdown(); ImGui::DestroyContext();
            SDL_DestroyRenderer( renderer ); SDL_FreeSurface( surface );
            if( !valid ) { throw std::runtime_error( "Missing or invalid preview assets" ); }
            std::cout << "Verified bundled font and all fixture textures\n";
        } else if( command == "normalize" && argc == 3 ) {
            std::cout << serialize( read( fs::u8path( argv[2] ) ) );
        } else {
            std::cerr << "ImmersionUIStudio [validate FILE | export FILE CONFIG_UI_DIR | render FILE OUTPUT.bmp [W H [TAB]] | normalize FILE | verify-assets]\n";
            return 2;
        }
    } catch( const std::exception &error ) {
        std::cerr << "UI Studio: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
