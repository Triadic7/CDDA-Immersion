#pragma once
#ifndef CATA_SRC_IMMERSION_UI_STUDIO_LAYOUT_H
#define CATA_SRC_IMMERSION_UI_STUDIO_LAYOUT_H

// Versioned, presentation-only configuration shared by CDDA and UI Studio.
// No scripting, file references, game commands or object identities are accepted.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

namespace immersion_studio
{
inline constexpr std::size_t max_bytes = 65536;
inline constexpr int version = 1;

inline const std::vector<std::string> &menus()
{
    static const std::vector<std::string> names = { "inventory", "crafting", "npc", "camp" };
    return names;
}

inline const std::vector<std::string> &components( const std::string &menu )
{
    static const std::map<std::string, std::vector<std::string>> values = {
        { "inventory", { "carried", "worn", "environment" } },
        { "crafting", { "recipes", "requirements", "result" } },
        { "npc", { "overview", "skills", "social", "health", "gear", "actions" } },
        { "camp", { "overview", "residents", "architect", "zones", "work", "schedule", "production" } }
    };
    return values.at( menu );
}

// These IDs are presentation slots, not arbitrary executable action strings.
// An exact permutation is required so no native control can disappear.
inline const std::vector<std::string> &toolbar( const std::string &menu )
{
    static const std::vector<std::string> inv = { "TAKE", "ALL_CONTENTS", "CONTENTS", "MAGAZINES",
        "DROP", "UNLOAD", "BULK_UNLOAD", "WIELD", "WEAR", "CONFIRM" };
    static const std::vector<std::string> craft = { "CONFIRM", "CYCLE_BATCH", "TOGGLE_FAVORITE",
        "CHOOSE_CRAFTER", "RELATED_RECIPES", "HELP_RECIPE", "HIDE_SHOW_RECIPE" };
    static const std::vector<std::string> empty;
    return menu == "inventory" ? inv : menu == "crafting" ? craft : empty;
}
inline const std::vector<std::string> &categories()
{
    static const std::vector<std::string> names = { "clothing", "weapons", "ammo", "medical", "food",
        "drink", "tools", "containers", "electronics", "books", "materials", "corpses", "misc" };
    return names;
}
inline bool contains( const std::vector<std::string> &values, const std::string &v )
{
    return std::find( values.begin(), values.end(), v ) != values.end();
}
inline bool permutation( const std::vector<std::string> &values, const std::vector<std::string> &expected )
{
    return values.size() == expected.size() &&
           std::set<std::string>( values.begin(), values.end() ) ==
           std::set<std::string>( expected.begin(), expected.end() );
}
inline const std::map<std::string, std::pair<double, double>> &numeric_fields()
{
    static const std::map<std::string, std::pair<double, double>> limits = {
        { "width", { 60, 100 } }, { "height", { 60, 100 } },
        { "padding", { 0, 16 } }, { "spacing", { 0, 12 } },
        { "frame_padding", { 0, 10 } }, { "rounding", { 0, 8 } },
        { "font_scale", { .85, 1.15 } }, { "row_scale", { 1.5, 2.6 } }
    };
    return limits;
}
inline bool color_field( const std::string &key )
{
    return key == "background" || key == "panel_background" || key == "accent" ||
           key == "border" || key == "text" ||
           ( key.rfind( "color_", 0 ) == 0 && contains( categories(), key.substr( 6 ) ) );
}
inline std::optional<std::uint32_t> rgb( const std::string &value )
{
    if( value.size() != 7 || value.front() != '#' ||
        value.find_first_not_of( "0123456789abcdefABCDEF", 1 ) != std::string::npos ) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>( std::stoul( value.substr( 1 ), nullptr, 16 ) );
}
inline std::string hex( std::uint32_t color )
{
    std::ostringstream out;
    out << '#' << std::uppercase << std::hex << std::setw( 6 ) << std::setfill( '0' ) << color;
    return out.str();
}
struct layout {
    std::string menu;
    std::map<std::string, double> numbers;
    std::map<std::string, std::uint32_t> colors;
    std::vector<std::string> order;
    std::vector<std::string> actions;
    std::vector<double> weights;

    double number( const std::string &key, double fallback ) const {
        const auto it = numbers.find( key );
        return it == numbers.end() ? fallback : it->second;
    }
    std::optional<std::uint32_t> color( const std::string &key ) const {
        const auto it = colors.find( key );
        return it == colors.end() ? std::nullopt : std::optional<std::uint32_t>( it->second );
    }
    int at( int visual_index ) const {
        const auto &native = components( menu );
        if( order.empty() ) {
            return visual_index;
        }
        return static_cast<int>( std::find( native.begin(), native.end(), order.at( visual_index ) ) -
                                 native.begin() );
    }
    int column( int native_index ) const {
        for( int i = 0; i < static_cast<int>( components( menu ).size() ); ++i ) {
            if( at( i ) == native_index ) {
                return i;
            }
        }
        return native_index;
    }
    float weight( int native_index, float fallback = 1.f ) const {
        return weights.empty() ? fallback : static_cast<float>( weights.at( native_index ) );
    }
    const std::vector<std::string> &action_order() const {
        return actions.empty() ? toolbar( menu ) : actions;
    }
};
inline layout defaults( const std::string &menu )
{
    layout value;
    value.menu = menu;
    return value;
}
inline bool validate( const layout &value, std::string &error )
{
    if( !contains( menus(), value.menu ) ) {
        error = "Unknown menu";
        return false;
    }
    for( const auto &entry : value.numbers ) {
        const auto limit = numeric_fields().find( entry.first );
        if( limit == numeric_fields().end() || !std::isfinite( entry.second ) ||
            entry.second < limit->second.first || entry.second > limit->second.second ||
            ( entry.first == "row_scale" && value.menu != "inventory" && value.menu != "crafting" ) ) {
            error = "Invalid numeric field: " + entry.first;
            return false;
        }
    }
    for( const auto &entry : value.colors ) {
        if( !color_field( entry.first ) || entry.second > 0xffffff ||
            ( ( entry.first == "background" || entry.first == "panel_background" ) &&
              std::max( { ( entry.second >> 16 ) & 255u, ( entry.second >> 8 ) & 255u,
                          entry.second & 255u } ) > 96u ) ) {
            error = "Invalid color (dark backgrounds only): " + entry.first;
            return false;
        }
    }
    if( !value.order.empty() && !permutation( value.order, components( value.menu ) ) ) {
        error = "Component order must retain every native component exactly once";
        return false;
    }
    if( !value.actions.empty() && !permutation( value.actions, toolbar( value.menu ) ) ) {
        error = "Toolbar must retain every supported native action exactly once";
        return false;
    }
    if( !value.weights.empty() ) {
        if( ( value.menu != "inventory" && value.menu != "crafting" ) ||
            value.weights.size() != 3 || std::any_of( value.weights.begin(), value.weights.end(),
        []( double w ) { return !std::isfinite( w ) || w < .65 || w > 1.6; } ) ) {
            error = "Panel weights require three values in [0.65, 1.6]";
            return false;
        }
    }
    error.clear();
    return true;
}

// Deliberately small JSON reader for the flat versioned schema. All accepted
// values are ASCII identifiers, finite numbers or homogeneous scalar arrays.
class reader
{
    const std::string &source;
    std::size_t pos = 0;
    void whitespace() {
        while( pos < source.size() && ( source[pos] == ' ' || source[pos] == '\t' ||
                                        source[pos] == '\r' || source[pos] == '\n' ) ) {
            ++pos;
        }
    }
    [[noreturn]] void fail( const std::string &message ) const {
        throw std::runtime_error( message + " at byte " + std::to_string( pos ) );
    }
    public:
    explicit reader( const std::string &text ) : source( text ) {}
    bool take( char c ) {
        whitespace();
        if( pos < source.size() && source[pos] == c ) {
            ++pos;
            return true;
        }
        return false;
    }
    void need( char c ) {
        if( !take( c ) ) {
            fail( std::string( "Expected " ) + c );
        }
    }
    std::string string() {
        need( '"' );
        std::string value;
        while( pos < source.size() ) {
            const char ch = source[pos++];
            if( ch == '"' ) {
                return value;
            }
            if( ch == '\\' || static_cast<unsigned char>( ch ) < 32 || value.size() >= 128 ) {
                fail( "Only plain schema identifiers and RGB strings are supported" );
            }
            value += ch;
        }
        fail( "Unterminated string" );
    }
    double number() {
        whitespace();
        const std::size_t start = pos;
        if( pos < source.size() && source[pos] == '-' ) {
            ++pos;
        }
        const auto digit = [&]() { return pos < source.size() && source[pos] >= '0' && source[pos] <= '9'; };
        if( !digit() ) {
            fail( "Expected finite number" );
        }
        if( source[pos] == '0' ) {
            ++pos;
        } else {
            while( digit() ) {
                ++pos;
            }
        }
        if( pos < source.size() && source[pos] == '.' ) {
            ++pos;
            if( !digit() ) {
                fail( "Expected fractional digit" );
            }
            while( digit() ) {
                ++pos;
            }
        }
        if( pos < source.size() && ( source[pos] == 'e' || source[pos] == 'E' ) ) {
            ++pos;
            if( pos < source.size() && ( source[pos] == '+' || source[pos] == '-' ) ) {
                ++pos;
            }
            if( !digit() ) {
                fail( "Expected exponent" );
            }
            while( digit() ) {
                ++pos;
            }
        }
        if( pos - start > 64 ) {
            fail( "Number too long" );
        }
        std::istringstream in( source.substr( start, pos - start ) );
        in.imbue( std::locale::classic() );
        double value = 0;
        if( !( in >> value ) || !std::isfinite( value ) ) {
            fail( "Invalid number" );
        }
        return value;
    }
    template<typename T, typename F>
    std::vector<T> array( F parse_element ) {
        need( '[' );
        std::vector<T> result;
        if( !take( ']' ) ) {
            do {
                if( result.size() >= 32 ) {
                    fail( "Too many array entries" );
                }
                result.push_back( parse_element() );
            } while( take( ',' ) );
            need( ']' );
        }
        return result;
    }
    bool done() {
        whitespace();
        return pos == source.size();
    }
};

inline std::optional<layout> parse( const std::string &text, std::string &error )
{
    if( text.size() > max_bytes ) {
        error = "Layout exceeds 64 KiB";
        return std::nullopt;
    }
    try {
        reader r( text );
        layout result;
        std::set<std::string> seen;
        r.need( '{' );
        if( !r.take( '}' ) ) {
            do {
                const std::string key = r.string();
                if( !seen.insert( key ).second ) {
                    throw std::runtime_error( "Duplicate field: " + key );
                }
                r.need( ':' );
                if( key == "version" ) {
                    if( r.number() != version ) {
                        throw std::runtime_error( "Unsupported schema version" );
                    }
                } else if( key == "menu" ) {
                    result.menu = r.string();
                } else if( key == "order" || key == "toolbar" ) {
                    auto values = r.array<std::string>( [&]() { return r.string(); } );
                    if( values.empty() ) {
                        throw std::runtime_error( "Empty order is not valid; omit field to inherit" );
                    }
                    ( key == "order" ? result.order : result.actions ) = std::move( values );
                } else if( key == "panel_weights" ) {
                    result.weights = r.array<double>( [&]() { return r.number(); } );
                    if( result.weights.empty() ) {
                        throw std::runtime_error( "Empty panel weights" );
                    }
                } else if( numeric_fields().count( key ) ) {
                    result.numbers[key] = r.number();
                } else if( color_field( key ) ) {
                    const auto value = rgb( r.string() );
                    if( !value ) {
                        throw std::runtime_error( "Invalid RGB: " + key );
                    }
                    result.colors[key] = *value;
                } else {
                    throw std::runtime_error( "Unknown field: " + key );
                }
            } while( r.take( ',' ) );
            r.need( '}' );
        }
        if( !r.done() || !seen.count( "version" ) || !seen.count( "menu" ) ) {
            throw std::runtime_error( "Missing version/menu or trailing JSON data" );
        }
        if( validate( result, error ) ) {
            return result;
        }
    } catch( const std::exception &err ) {
        error = err.what();
    }
    return std::nullopt;
}

inline std::string serialize( const layout &value )
{
    std::ostringstream out;
    out.imbue( std::locale::classic() );
    out << "{\n  \"version\": " << version << ",\n  \"menu\": \"" << value.menu << '"';
    for( const auto &entry : value.numbers ) {
        out << ",\n  \"" << entry.first << "\": " << std::setprecision( 8 ) << entry.second;
    }
    for( const auto &entry : value.colors ) {
        out << ",\n  \"" << entry.first << "\": \"" << hex( entry.second ) << '"';
    }
    const auto strings = [&]( const char *key, const std::vector<std::string> &values ) {
        if( !values.empty() ) {
            out << ",\n  \"" << key << "\": [";
            for( std::size_t i = 0; i < values.size(); ++i ) {
                out << ( i ? ", " : "" ) << '"' << values[i] << '"';
            }
            out << ']';
        }
    };
    strings( "order", value.order );
    strings( "toolbar", value.actions );
    if( !value.weights.empty() ) {
        out << ",\n  \"panel_weights\": [";
        for( std::size_t i = 0; i < value.weights.size(); ++i ) {
            out << ( i ? ", " : "" ) << value.weights[i];
        }
        out << ']';
    }
    out << "\n}\n";
    return out.str();
}
inline std::optional<layout> load( const std::filesystem::path &file, std::string &error )
{
    std::ifstream input( file, std::ios::binary );
    if( !input ) {
        error = "Cannot open layout file";
        return std::nullopt;
    }
    std::string text( max_bytes + 1, '\0' );
    input.read( &text[0], static_cast<std::streamsize>( text.size() ) );
    text.resize( static_cast<std::size_t>( input.gcount() ) );
    if( input.bad() ) {
        error = "Cannot read layout file";
        return std::nullopt;
    }
    // Excel/Notepad and PowerShell may write UTF-8 BOM.
    if( text.rfind( "\xEF\xBB\xBF", 0 ) == 0 ) {
        text.erase( 0, 3 );
    }
    return parse( text, error );
}
} // namespace immersion_studio
#endif
