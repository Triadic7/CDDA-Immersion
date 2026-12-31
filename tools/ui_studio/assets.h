#pragma once
#include <SDL.h>
#include <imgui/imgui.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>

namespace studio_assets
{
// Only shipped, local, bounded preview assets; never touch game saves.
inline std::filesystem::path directory()
{
    char *base = SDL_GetBasePath();
    auto result = base ? std::filesystem::u8path( base ) / "assets" : std::filesystem::path( "assets" );
    SDL_free( base );
    return result;
}
inline ImFont *font = nullptr;
inline std::map<std::string, SDL_Texture *> textures;
inline SDL_Renderer *renderer = nullptr;
inline void init( SDL_Renderer *r )
{
    renderer = r;
    ImGui::GetIO().Fonts->AddFontDefault();
    const auto file = directory() / "Terminus.ttf";
    if( std::filesystem::exists( file ) ) {
        font = ImGui::GetIO().Fonts->AddFontFromFileTTF( file.u8string().c_str(), 16.f );
    }
}
inline SDL_Texture *get( const std::string &id )
{
    if( const auto found = textures.find( id ); found != textures.end() ) {
        return found->second;
    }
    SDL_Texture *texture = nullptr;
    std::ifstream in( directory() / ( id + ".rgba" ), std::ios::binary );
    unsigned char header[8]{};
    if( in.read( reinterpret_cast<char *>( header ), 8 ) ) {
        const auto number = [&]( int o ) {
            return static_cast<unsigned>( header[o] ) | ( static_cast<unsigned>( header[o+1] ) << 8 ) |
                   ( static_cast<unsigned>( header[o+2] ) << 16 ) | ( static_cast<unsigned>( header[o+3] ) << 24 );
        };
        const unsigned w = number( 0 ), h = number( 4 );
        if( w > 0 && h > 0 && w <= 256 && h <= 256 ) {
            std::vector<unsigned char> pixels( w*h*4 );
            if( in.read( reinterpret_cast<char *>( pixels.data() ), pixels.size() ) && in.peek() == EOF ) {
                texture = SDL_CreateTexture( renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h );
                if( texture && SDL_UpdateTexture( texture, nullptr, pixels.data(), w*4 ) != 0 ) {
                    SDL_DestroyTexture( texture ); texture = nullptr;
                }
                if( texture ) {
                    SDL_SetTextureBlendMode( texture, SDL_BLENDMODE_BLEND );
                    SDL_SetTextureScaleMode( texture, SDL_ScaleModeNearest );
                }
            }
        }
    }
    textures[id] = texture;
    return texture;
}
inline void draw( const std::string &id, ImVec2 start, float size )
{
    if( auto *texture = get( id ) ) {
        int w = 0, h = 0;
        SDL_QueryTexture( texture, nullptr, nullptr, &w, &h );
        if( w <= 0 || h <= 0 ) { return; }
        const float factor = size / static_cast<float>( w > h ? w : h );
        const ImVec2 a( start.x + (size-w*factor)/2, start.y + (size-h*factor)/2 );
        const ImVec2 b( a.x + w*factor, a.y + h*factor );
        ImGui::GetWindowDrawList()->AddImage( (ImTextureID)(intptr_t)texture, a, b );
    }
}
inline void shutdown()
{
    for( auto &entry : textures ) { if( entry.second ) { SDL_DestroyTexture( entry.second ); } }
    textures.clear();
    font = nullptr;
    renderer = nullptr;
}
}
