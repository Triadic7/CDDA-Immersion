#pragma once
#include "immersion_ui_studio_style.h"
#include <cctype>

// Representative data, not a game simulation. Native actions are never executed here.
namespace studio_preview
{
using immersion_studio::layout;
inline std::string title( const std::string &id )
{
    std::string s = id;
    std::replace( s.begin(), s.end(), '_', ' ' );
    if( !s.empty() ) {
        s[0] = static_cast<char>( std::toupper( static_cast<unsigned char>( s[0] ) ) );
    }
    return s;
}
struct item {
    const char *name;
    int category;
    int panel;
    bool container;
};
struct state {
    std::vector<item> items = { { "Backpack", 7, 0, true }, { "Bandage (4)", 3, 0, false },
        { "Pocket knife", 6, 0, false }, { "Jeans", 0, 1, true }, { "Boots", 0, 1, false },
        { "Baseball bat", 1, 1, false }, { "Zombie corpse", 11, 2, true },
        { "Clean water", 5, 2, false }, { "9mm ammunition (12)", 2, 2, false } };
    int selected = 0;
    int recipe = 0;
    int tab = 0;
    bool expanded = true;
    bool pockets = false;
    std::string notice;
};
inline ImVec4 item_color( const layout &value, int category )
{
    static const std::uint32_t colors[] = { 0xA9BCFF, 0xFFAAAA, 0xFFD18A, 0xA0E6B5, 0xE5D69A,
        0xA1DDEB, 0xE8C3A0, 0xD2B5F5, 0x9FCBF5, 0xE8B7D6, 0xC5CCD2, 0xE6E69A, 0xE0E0E0 };
    return immersion_studio::readable( immersion_studio::color( value.color(
                "color_" + immersion_studio::categories()[category] ).value_or( colors[category] ) ),
                ImGui::GetStyleColorVec4( ImGuiCol_ChildBg ) );
}
inline const char *action_label( const std::string &id, bool crafting )
{
    static const std::map<std::string, const char *> labels = {
        { "TAKE", "Take" }, { "ALL_CONTENTS", "Take all" }, { "CONTENTS", "Take contents" },
        { "MAGAZINES", "Take magazine ammo" }, { "DROP", "Drop" }, { "UNLOAD", "Unload all" },
        { "BULK_UNLOAD", "Unload magazines" }, { "WIELD", "Wield" }, { "WEAR", "Wear" },
        { "CYCLE_BATCH", "Batch" }, { "TOGGLE_FAVORITE", "Favorite" }, { "CHOOSE_CRAFTER", "Crafter" },
        { "RELATED_RECIPES", "Related" }, { "HELP_RECIPE", "Describe" }, { "HIDE_SHOW_RECIPE", "Show / hide" }
    };
    return id == "CONFIRM" ? ( crafting ? "Craft" : "Item actions" ) : labels.at( id );
}
inline void toolbar( const layout &value, state &preview )
{
    const bool craft = value.menu == "crafting";
    bool first = true;
    for( const auto &id : value.action_order() ) {
        if( !craft ) {
            const int panel = preview.items[preview.selected].panel;
            const bool ground = id == "TAKE" || id == "ALL_CONTENTS" || id == "CONTENTS" || id == "MAGAZINES";
            const bool owned = id == "DROP" || id == "UNLOAD" || id == "BULK_UNLOAD";
            if( ( ground && panel != 2 ) || ( owned && panel == 2 ) ) {
                continue;
            }
        }
        const char *label = action_label( id, craft );
        if( !first && ImGui::GetContentRegionAvail().x > ImGui::CalcTextSize( label ).x + 12.f ) {
            ImGui::SameLine();
        }
        first = false;
        if( ImGui::Button( label ) ) {
            preview.notice = std::string( "Preview: " ) + label;
        }
    }
    if( ImGui::Button( "Vanilla menu" ) ) { preview.notice = "Classic menu in game"; }
    ImGui::SameLine();
    if( ImGui::Button( "Close" ) ) { preview.notice = "Close menu in game"; }
    ImGui::SameLine();
    if( ImGui::Button( "Options" ) ) {
        ImGui::OpenPopup( "preview_options" );
    }
    if( ImGui::BeginPopup( "preview_options" ) ) {
        ImGui::Checkbox( "Pockets view", &preview.pockets );
        ImGui::TextUnformatted( "Native settings are retained in the game." );
        ImGui::EndPopup();
    }
}
inline void inventory( const layout &value, state &preview )
{
    if( ImGui::Button( preview.expanded ? "Collapse all" : "Expand all" ) ) {
        preview.expanded = !preview.expanded;
    }
    ImGui::SameLine(); ImGui::Checkbox( "Pockets", &preview.pockets );
    const char *labels[] = { "Inventory (8.6 / 25 kg)", "Worn / wielded", "Environment" };
    const float height = std::max( 80.f, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 5 );
    if( ImGui::BeginTable( "preview_inventory", 3, ImGuiTableFlags_BordersInnerV |
                          ImGuiTableFlags_SizingStretchSame, ImVec2( 0, height ) ) ) {
        for( int col = 0; col < 3; ++col ) {
            const int panel = value.at( col );
            ImGui::TableSetupColumn( labels[panel], ImGuiTableColumnFlags_WidthStretch, value.weight( panel ) );
        }
        ImGui::TableHeadersRow(); ImGui::TableNextRow();
        for( int col = 0; col < 3; ++col ) {
            const int panel = value.at( col );
            ImGui::TableSetColumnIndex( col ); ImGui::PushID( panel );
            ImGui::BeginChild( "items", ImVec2( 0, height - ImGui::GetFrameHeightWithSpacing() ), true );
            for( int i = 0; i < static_cast<int>( preview.items.size() ); ++i ) {
                const auto &it = preview.items[i];
                if( it.panel != panel ) { continue; }
                ImGui::PushID( i );
                ImGui::PushStyleColor( ImGuiCol_Text, item_color( value, it.category ) );
                if( ImGui::Selectable( it.name, i == preview.selected, 0,
                                      ImVec2( 0, immersion_studio::row_height( value, ImGui::GetTextLineHeightWithSpacing(), 2.f ) ) ) ) {
                    preview.selected = i;
                }
                ImGui::PopStyleColor();
                if( ImGui::IsItemHovered() && it.category == 0 ) {
                    ImGui::SetTooltip( "Equipment comparison (sample)\nCoverage: legs 90%%\nWarmth: +4\nEncumbrance: +2" );
                }
                if( ImGui::BeginDragDropSource() ) {
                    ImGui::SetDragDropPayload( "STUDIO_PREVIEW_ITEM", &i, sizeof( i ) );
                    ImGui::TextUnformatted( it.name ); ImGui::EndDragDropSource();
                }
                if( ImGui::BeginPopupContextItem( "item_actions" ) ) {
                    if( ImGui::MenuItem( panel == 2 ? "Take" : "Drop" ) ) {
                        preview.items[i].panel = panel == 2 ? 0 : 2;
                    }
                    if( ImGui::MenuItem( "Wear" ) ) { preview.items[i].panel = 1; }
                    if( ImGui::MenuItem( "Item actions" ) ) { preview.notice = "Sample item actions"; }
                    ImGui::EndPopup();
                }
                if( it.container && preview.expanded ) {
                    if( preview.pockets ) {
                        ImGui::TextDisabled( "  Pocket 1" );
                    }
                    ImGui::TextColored( item_color( value, 12 ), "    %s", panel == 2 ? "Wallet" : "Small contents" );
                }
                ImGui::PopID();
            }
            ImGui::EndChild();
            if( ImGui::BeginDragDropTarget() ) {
                if( const auto *payload = ImGui::AcceptDragDropPayload( "STUDIO_PREVIEW_ITEM" ) ) {
                    if( payload->DataSize == sizeof( int ) ) {
                        const int index = *static_cast<const int *>( payload->Data );
                        if( index >= 0 && index < static_cast<int>( preview.items.size() ) ) {
                            preview.items[index].panel = panel;
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    toolbar( value, preview );
}
inline void crafting( const layout &value, state &preview )
{
    for( const char *tab : { "All", "Food", "Tools", "Clothing" } ) {
        ImGui::Button( tab ); ImGui::SameLine();
    }
    ImGui::Button( "Filter" );
    const float height = std::max( 80.f, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 5 );
    const char *labels[] = { "Recipes", "Requirements", "Recipe result" };
    const char *recipes[] = { "Bandage", "Wooden spear", "Clean water", "Makeshift backpack" };
    if( ImGui::BeginTable( "preview_craft", 3, ImGuiTableFlags_BordersInnerV |
                          ImGuiTableFlags_SizingStretchSame, ImVec2( 0, height ) ) ) {
        for( int col = 0; col < 3; ++col ) {
            const int p = value.at( col );
            ImGui::TableSetupColumn( labels[p], ImGuiTableColumnFlags_WidthStretch, value.weight( p ) );
        }
        ImGui::TableHeadersRow(); ImGui::TableNextRow();
        for( int p = 0; p < 3; ++p ) {
            ImGui::TableSetColumnIndex( value.column( p ) ); ImGui::PushID( p );
            ImGui::BeginChild( "craft_panel", ImVec2( 0, height - ImGui::GetFrameHeightWithSpacing() ), true );
            if( p == 0 ) {
                for( int i = 0; i < 4; ++i ) {
                    if( ImGui::Selectable( recipes[i], preview.recipe == i, 0,
                                          ImVec2( 0, immersion_studio::row_height( value, ImGui::GetFontSize(), 1.8f ) ) ) ) {
                        preview.recipe = i;
                    }
                }
            } else if( p == 1 ) {
                ImGui::TextUnformatted( "Time: 15 minutes" ); ImGui::Separator();
                ImGui::TextColored( ImVec4( .6f, .85f, .65f, 1 ), "Available tools" );
                ImGui::TextUnformatted( "Cutting quality 1" ); ImGui::TextUnformatted( "Rag (2)" );
            } else {
                ImGui::TextUnformatted( recipes[preview.recipe] ); ImGui::Separator();
                ImGui::TextWrapped( "Representative recipe result. Live requirements, recipes and mechanics remain in CDDA." );
            }
            ImGui::EndChild(); ImGui::PopID();
        }
        ImGui::EndTable();
    }
    toolbar( value, preview );
}
inline void tabs( const layout &value, state &preview )
{
    const auto &names = immersion_studio::components( value.menu );
    for( int col = 0; col < static_cast<int>( names.size() ); ++col ) {
        if( col ) { ImGui::SameLine(); }
        const int i = value.at( col );
        if( preview.tab == i ) { ImGui::PushStyleColor( ImGuiCol_Button, ImGui::GetStyleColorVec4( ImGuiCol_ButtonActive ) ); }
        const bool selected = preview.tab == i;
        if( ImGui::Button( title( names[i] ).c_str() ) ) { preview.tab = i; }
        if( selected ) { ImGui::PopStyleColor(); }
    }
    ImGui::Separator();
    ImGui::TextUnformatted( title( names[preview.tab % names.size()] ).c_str() );
    ImGui::BeginChild( "tab_body", ImVec2( 0, -ImGui::GetFrameHeightWithSpacing() * 2 ), true );
    if( value.menu == "npc" ) {
        ImGui::TextUnformatted( "Morgan Hayes" );
        ImGui::TextUnformatted( "Friendly survivor" );
        ImGui::Separator(); ImGui::TextUnformatted( "Activity: Reading" );
        ImGui::TextUnformatted( "Traits: Curious, cautious" );
        ImGui::TextUnformatted( "Health: Good" );
    } else {
        ImGui::TextUnformatted( "Riverside shelter" );
        ImGui::Separator(); ImGui::TextUnformatted( "Residents: 4" );
        ImGui::TextUnformatted( "Stockpile: Food / tools / materials" );
        ImGui::TextUnformatted( "Work: 2 active jobs" );
    }
    ImGui::EndChild();
    if( ImGui::Button( "Classic (F8)" ) ) { preview.notice = "Classic menu in game"; }
    ImGui::SameLine();
    if( ImGui::Button( "Close" ) ) { preview.notice = "Close menu in game"; }
}
inline void draw( const layout &value, state &preview )
{
    immersion_studio::font( value );
    if( value.menu == "inventory" ) { inventory( value, preview ); }
    else if( value.menu == "crafting" ) { crafting( value, preview ); }
    else { tabs( value, preview ); }
    if( !preview.notice.empty() ) { ImGui::TextUnformatted( preview.notice.c_str() ); }
}
} // namespace studio_preview
