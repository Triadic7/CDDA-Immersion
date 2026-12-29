#include "immersion_ui_studio_layout.h"
#include <iostream>

int main()
{
    using namespace immersion_studio;
    std::string error;
    int checks = 0;
    int failures = 0;
    auto check = [&]( bool result, const char *label ) {
        ++checks;
        if( !result ) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    };
    for( const auto &menu : menus() ) {
        auto original = defaults( menu );
        auto roundtrip = parse( serialize( original ), error );
        check( roundtrip && roundtrip->menu == menu, "default roundtrip" );
        original.order = components( menu );
        std::reverse( original.order.begin(), original.order.end() );
        original.actions = toolbar( menu );
        std::reverse( original.actions.begin(), original.actions.end() );
        original.colors["accent"] = 0x444444;
        original.numbers["width"] = 90;
        if( original.order.size() == 3 ) {
            original.weights = { .8, 1.2, 1.0 };
        }
        roundtrip = parse( serialize( original ), error );
        check( roundtrip && roundtrip->order == original.order && roundtrip->actions == original.actions &&
               roundtrip->weights == original.weights && roundtrip->colors == original.colors,
               "custom layout roundtrip" );
        for( int i = 0; i < static_cast<int>( original.order.size() ); ++i ) {
            check( original.column( original.at( i ) ) == i, "native identity preserved" );
        }
    }
    for( const std::string bad : {
         "{}", "{\"version\":2,\"menu\":\"inventory\"}",
         "{\"version\":1,\"menu\":\"inventory\",\"width\":10}",
         "{\"version\":1,\"menu\":\"inventory\",\"order\":[\"carried\",\"carried\",\"worn\"]}",
         "{\"version\":1,\"menu\":\"inventory\",\"toolbar\":[\"DROP\"]}",
         "{\"version\":1,\"menu\":\"inventory\",\"background\":\"#FFFFFF\"}",
         "{\"version\":1,\"menu\":\"inventory\",\"run\":\"DROP\"}",
         "{\"version\":1,\"menu\":\"inventory\",\"width\":90,\"width\":95}",
         "{\"version\":1,\"menu\":\"inventory\",\"width\":1e999}",
         "{\"version\":1,\"menu\":\"npc\",\"row_scale\":2}",
         "{\"version\":1,\"menu\":\"camp\",\"panel_weights\":[1,1,1]}",
         "{\"version\":1,\"menu\":\"inventory\",\"panel_weights\":[0,1,1]}",
         "{\"version\":1,\"menu\":\"inventory\",\"accent\":\"#ZZZZZZ\"} trailing" } ) {
        check( !parse( bad, error ), "invalid layout rejected" );
    }
    check( !parse( std::string( max_bytes + 1, ' ' ), error ), "size limit" );
    std::cout << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
