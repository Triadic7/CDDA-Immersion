#pragma once
#include "immersion_ui_studio_style.h"
#include "assets.h"
#include <cctype>
#include <cstring>
#include <cstdio>

// Source-shaped fixtures: native menu widgets and action labels, with sandbox
// state rather than a save game or gameplay simulation.
namespace studio_preview
{
using immersion_studio::layout;
inline std::string title( std::string s )
{
    std::replace( s.begin(), s.end(), '_', ' ' );
    if( !s.empty() ) { s[0] = static_cast<char>( std::toupper( static_cast<unsigned char>( s[0] ) ) ); }
    return s;
}
inline bool matches( std::string name, std::string query )
{
    auto lower = []( std::string &s ) { for( char &c : s ) { c = static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) ); } };
    lower( name ); lower( query );
    return name.find( query ) != std::string::npos;
}
struct item {
    const char *name, *id;
    int category, panel;
    float weight;
    bool container = false, open = true, marked = false;
    int parent = -1;
};
struct recipe {
    const char *name, *id, *category, *subcategory, *time, *skill, *tools, *components, *description;
    int color;
    bool available;
};
inline const std::vector<recipe> recipes = {
    {"Bandages", "bandages", "Medical", "First aid", "5 minutes", "Health care (1)", "Cutting (1)", "2 rags", "A strip of clean fabric for dressing wounds.", 3, true},
    {"Wooden spear", "spear_wood", "Weapons", "Melee", "45 minutes", "Fabrication (2)", "Cutting (1)", "1 long stick; 1 rag", "A sharpened wooden spear.", 1, true},
    {"Cudgel", "cudgel", "Weapons", "Melee", "15 minutes", "Fabrication (1)", "Cutting (1)", "1 heavy stick", "A simple wooden striking weapon.", 1, true},
    {"Clean water", "water_clean", "Food", "Drinks", "10 minutes", "Cooking (1)", "Boiling (1); heat source", "1 unit of water", "Water that has been purified.", 5, true},
    {"Vegetable soup", "soup_veggy", "Food", "Meals", "30 minutes", "Cooking (2)", "Cooking (2); heat source", "2 vegetables; 1 clean water", "A warm vegetable soup.", 4, false},
    {"Backpack", "backpack", "Armor", "Storage", "2 hours", "Tailoring (3)", "Sewing (2)", "20 rags; 20 thread", "A fabric backpack with several pockets.", 7, false},
    {"T-shirt", "tshirt", "Armor", "Torso", "45 minutes", "Tailoring (1)", "Sewing (1)", "8 rags; 10 thread", "A lightweight cotton shirt.", 0, true},
    {"Hammer", "hammer", "Tools", "Workshop", "30 minutes", "Fabrication (2)", "Hammering (1)", "1 pipe; 1 stick", "A basic hammer.", 6, false},
    {"Sewing kit", "sewing_kit", "Tools", "Workshop", "15 minutes", "Tailoring (1)", "Cutting (1)", "1 needle; 10 thread", "A kit for clothing repairs.", 6, true},
    {"Flashlight", "flashlight", "Electronics", "Lighting", "1 hour", "Electronics (2)", "Soldering (1)", "1 battery; 1 LED; 1 case", "A portable light.", 8, false},
    {"Rag", "rag", "Other", "Materials", "1 minute", "Fabrication (0)", "Cutting (1)", "1 damaged fabric item", "A scrap of cloth.", 10, true},
    {"9mm ammunition", "9mm", "Ammo", "Pistol", "15 minutes", "Fabrication (3)", "Reloading press", "1 case; primer; powder", "A sample ammunition recipe.", 2, false},
    {"Disinfectant", "disinfectant", "Chemicals", "Medical", "20 minutes", "Applied science (2)", "Chemistry set", "Chemical ingredients", "A sample chemical recipe.", 3, false},
    {"Practice first aid", "manual_first_aid", "Practice", "Health care", "30 minutes", "Health care (1)", "First aid supplies", "Practice materials", "A sample skill practice entry.", 9, true}
};
struct state {
    std::vector<item> items = { {"Backpack","backpack",7,0,1.2f,true},
        {"Bandages (4)","bandages",3,0,.1f,false,true,false,0},
        {"Pocket knife","pockknife",6,0,.15f}, {"Clean water (2)","water_clean",5,0,.5f},
        {"Baseball bat","bat",1,1,.9f}, {"T-shirt","tshirt",0,1,.2f},
        {"Jeans","jeans",0,1,.5f,true}, {"Boots","boots",0,1,1.1f},
        {"Zombie corpse","corpse",11,2,74.f,true},
        {"Wallet","wallet_leather",7,2,.1f,false,true,false,8},
        {"9mm ammunition (12)","9mm",2,2,.12f,false,true,false,8},
        {"Plastic bottle","bottle_plastic",7,2,.06f} };
    int selected = 0, recipe_index = 0, tab = 0, craft_category = 0, craft_subcategory = 0, resident = 0;
    int view[3]{}, sort[3]{}, priority[4][5]{{2,1,3,0,1},{1,2,0,3,1},{3,0,1,2,1},{0,1,2,1,3}};
    char filters[3][128]{}, recipe_filter[128]{}, catalog_filter[128]{};
    bool nearby = true, batch = false, favorite = false, hourly = true, matrix = false, study = true;
    bool zones[3]{true,true,true};
    int hours[24]{0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,2,2,0,0,0,0,0};
    int placement = 0, construction = 0, production = 0;
    std::set<int> draft;
    std::string notice;
};
inline ImVec4 item_color( const layout &value, int category )
{
    static const std::uint32_t colors[] = {0xA9BCFF,0xFFAAAA,0xFFD18A,0xA0E6B5,0xE5D69A,0xA1DDEB,
        0xE8C3A0,0xD2B5F5,0x9FCBF5,0xE8B7D6,0xC5CCD2,0xE6E69A,0xE0E0E0};
    return immersion_studio::readable( immersion_studio::color( value.color(
                "color_" + immersion_studio::categories()[category] ).value_or( colors[category] ) ),
                ImGui::GetStyleColorVec4( ImGuiCol_ChildBg ) );
}
inline bool button( const char *label, state &p )
{
    if( ImGui::Button( label ) ) { p.notice = std::string("Preview: ") + label; return true; }
    return false;
}
inline void same_if_fits( const char *label )
{
    const auto end = ImGui::GetItemRectMax();
    const auto window = ImGui::GetWindowPos();
    if( end.x + ImGui::CalcTextSize( label ).x + ImGui::GetStyle().FramePadding.x*2 +
        ImGui::GetStyle().ItemSpacing.x < window.x + ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x ) {
        ImGui::SameLine();
    }
}
inline const char *action_label( const std::string &id, bool crafting )
{
    static const std::map<std::string,const char *> labels = {
        {"TAKE","Take"},{"ALL_CONTENTS","Take all"},{"CONTENTS","Take contents"},{"MAGAZINES","Take magazine ammo"},
        {"DROP","Drop"},{"UNLOAD","Unload all"},{"BULK_UNLOAD","Unload magazines"},{"WIELD","Wield"},{"WEAR","Wear"},
        {"CYCLE_BATCH","Batch"},{"TOGGLE_FAVORITE","Favorite"},{"CHOOSE_CRAFTER","Crafter"},
        {"RELATED_RECIPES","Related"},{"HELP_RECIPE","Describe"},{"HIDE_SHOW_RECIPE","Show / hide"} };
    return id == "CONFIRM" ? ( crafting ? "Craft" : "Item actions" ) : labels.at( id );
}
inline void move_item( state &p, int index, int panel )
{
    if( index < 0 || index >= static_cast<int>(p.items.size()) ) { return; }
    auto &it = p.items[index];
    it.panel = panel; it.parent = -1;
    for( auto &child : p.items ) { if( child.parent == index ) { child.panel = panel; } }
}
inline void toolbar( const layout &value, state &p )
{
    const bool craft = value.menu == "crafting";
    bool first = true;
    for( const auto &id : value.action_order() ) {
        auto &item = p.items[p.selected];
        if( !craft ) {
            const bool ground = id == "TAKE" || id == "ALL_CONTENTS" || id == "CONTENTS" || id == "MAGAZINES";
            const bool owned = id == "DROP" || id == "UNLOAD" || id == "BULK_UNLOAD";
            if( ( ground && item.panel != 2 ) || ( owned && item.panel == 2 ) ) { continue; }
        }
        const char *label = action_label( id, craft );
        if( !first ) { same_if_fits( label ); }
        first = false;
        const bool enabled = craft ? id != "CONFIRM" || recipes[p.recipe_index].available :
            ( id != "ALL_CONTENTS" && id != "CONTENTS" && id != "MAGAZINES" && id != "UNLOAD" && id != "BULK_UNLOAD" ) || item.container;
        ImGui::BeginDisabled( !enabled );
        if( button( label, p ) ) {
            if( craft ) {
                if( id == "CYCLE_BATCH" ) { p.batch = !p.batch; }
                if( id == "TOGGLE_FAVORITE" ) { p.favorite = !p.favorite; }
            } else {
                if( id == "TAKE" ) { move_item( p, p.selected, 0 ); }
                if( id == "DROP" ) { move_item( p, p.selected, 2 ); }
                if( id == "WEAR" || id == "WIELD" ) { move_item( p, p.selected, 1 ); }
                if( id == "CONTENTS" || id == "ALL_CONTENTS" ) {
                    for( int i = 0; i < static_cast<int>(p.items.size()); ++i ) {
                        if( p.items[i].parent == p.selected ) { move_item( p, i, 0 ); }
                    }
                }
            }
        }
        ImGui::EndDisabled();
    }
    if( craft ) { button( "Keybindings", p ); ImGui::SameLine(); }
    button( "Vanilla menu", p ); ImGui::SameLine(); button( craft ? "Close" : "Quit", p ); ImGui::SameLine();
    if( ImGui::Button( "Options" ) ) { ImGui::OpenPopup( "preview_options" ); }
    if( ImGui::BeginPopup( "preview_options" ) ) {
        if( !craft ) {
            bool pockets = p.view[0] == 3;
            if( ImGui::Checkbox( "Pockets (advanced)", &pockets ) ) { p.view[0] = p.view[2] = pockets ? 3 : 0; }
        }
        ImGui::TextUnformatted( "Change appearance using Studio controls." );
        ImGui::EndPopup();
    }
}
inline void row( const layout &value, const char *name, const char *id, int category, bool selected,
                 float height, const char *suffix, bool &clicked )
{
    const ImVec2 start = ImGui::GetCursorScreenPos();
    clicked = ImGui::Selectable( "##row", selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2( 0, height ) );
    const ImVec2 end = ImGui::GetCursorScreenPos();
    const auto right = ImGui::GetItemRectMax();
    auto *draw = ImGui::GetWindowDrawList();
    studio_assets::draw( id, start, height );
    const float y = start.y + (height - ImGui::GetFontSize())/2;
    const float x = start.x + height + 4;
    const float stat = suffix ? ImGui::CalcTextSize( suffix ).x + 6.f : 0.f;
    draw->PushClipRect( start, ImVec2( std::max( x, right.x-stat ), right.y ), true );
    draw->AddText( ImVec2( x,y ), ImGui::GetColorU32( item_color( value, category ) ), name );
    draw->PopClipRect();
    if( suffix ) { draw->AddText( ImVec2( right.x-stat,y ), ImGui::GetColorU32( ImGuiCol_Text ), suffix ); }
    // Keep the selectable as LastItem so hover, context and drag all use the row.
    (void)end;
}
inline void inventory( const layout &v, state &p )
{
    const char *labels[] = {"Inventory (8.6 / 25 kg)","Worn / wielded","Environment"};
    const float height = std::max( 100.f, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing()*5 );
    if( ImGui::BeginTable( "preview_inventory",3,ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame,ImVec2(0,height) ) ) {
        for( int col=0; col<3; ++col ) { int panel=v.at(col); ImGui::TableSetupColumn(labels[panel],ImGuiTableColumnFlags_WidthStretch,v.weight(panel)); }
        ImGui::TableHeadersRow(); ImGui::TableNextRow();
        for( int col=0; col<3; ++col ) {
            int panel=v.at(col); ImGui::TableSetColumnIndex(col); ImGui::PushID(panel);
            ImGui::SetNextItemWidth(-1); ImGui::InputTextWithHint("##search","Search...",p.filters[panel],sizeof(p.filters[panel]));
            const char *sorts[]={"Original order","Name","Category","Weight","Volume"};
            ImGui::SetNextItemWidth(-1); ImGui::Combo("##sort",&p.sort[panel],sorts,5);
            if(panel!=1) {
                const char *views[]={"Containers","Categories","Flat","Pockets (advanced)"};
                ImGui::SetNextItemWidth(-1); ImGui::Combo("##view",&p.view[panel],views,4);
            } else { ImGui::TextUnformatted("Equipment and clothing layers"); }
            if(panel==2) { ImGui::Checkbox("All reachable adjacent tiles",&p.nearby); }
            if(ImGui::SmallButton("Expand all")) { for(auto &it:p.items) if(it.panel==panel) it.open=true; }
            ImGui::SameLine();
            if(ImGui::SmallButton("Collapse all")) { for(auto &it:p.items) if(it.panel==panel) it.open=false; }
            if(ImGui::SmallButton("Select all")) { for(auto &it:p.items) if(it.panel==panel) it.marked=true; }
            ImGui::SameLine();
            if(ImGui::SmallButton("Clear selection")) { for(auto &it:p.items) if(it.panel==panel) it.marked=false; }
            ImGui::BeginChild("items",ImVec2(0,std::max(40.f,height-ImGui::GetFrameHeightWithSpacing()*7)),true);
            if(panel==2) ImGui::TextUnformatted("Ground (here)");
            if(panel==1) ImGui::TextUnformatted("Wielded / worn");
            std::vector<int> shown;
            for(int i=0;i<static_cast<int>(p.items.size());++i) {
                auto &it=p.items[i]; if(it.panel!=panel||!matches(it.name,p.filters[panel])) continue;
                if(it.parent>=0 && (p.view[panel]==0||p.view[panel]==3) && !p.items[it.parent].open && !p.filters[panel][0]) continue;
                shown.push_back(i);
            }
            if(p.sort[panel] && (p.view[panel]==1||p.view[panel]==2||panel==1)) std::stable_sort(shown.begin(),shown.end(),[&](int a,int b){
                const auto &x=p.items[a],&y=p.items[b];
                if(p.sort[panel]==2) return x.category<y.category;
                if(p.sort[panel]>=3) return x.weight>y.weight;
                return std::strcmp(x.name,y.name)<0;
            });
            for(int i:shown) {
                auto &it=p.items[i]; ImGui::PushID(i);
                bool nested=it.parent>=0&&(p.view[panel]==0||p.view[panel]==3);
                if(nested) {
                    if(p.view[panel]==3) ImGui::TextDisabled("  Pocket");
                    ImGui::Indent(ImGui::GetFontSize());
                }
                if(it.container && (p.view[panel]==0||p.view[panel]==3)) {
                    if(ImGui::SmallButton(it.open?"-":"+")) it.open=!it.open;
                    ImGui::SameLine();
                }
                ImGui::Checkbox("##mark",&it.marked); ImGui::SameLine();
                char weight[24]; std::snprintf(weight,sizeof(weight),"%.2f kg",it.weight);
                bool selected=false; row(v,it.name,it.id,it.category,p.selected==i||it.marked,
                    immersion_studio::row_height(v,ImGui::GetTextLineHeightWithSpacing(),2.f),weight,selected);
                if(selected) {
                    p.selected=i;
                    if(ImGui::IsMouseDoubleClicked(0)) { if(it.container) it.open=!it.open; else if(panel==2) move_item(p,i,0); }
                }
                if(ImGui::IsItemHovered()&&it.category==0) ImGui::SetTooltip("Coverage: 90%%\nWarmth: +4\nEncumbrance: +2 (sample)");
                if(ImGui::BeginDragDropSource()) {
                    ImGui::SetDragDropPayload("STUDIO_ITEM",&i,sizeof(i)); ImGui::TextUnformatted(it.name); ImGui::EndDragDropSource();
                }
                if(ImGui::BeginPopupContextItem("item_actions")) {
                    p.selected=i;
                    if(ImGui::MenuItem(panel==2?"Take":"Drop")) move_item(p,i,panel==2?0:2);
                    if(ImGui::MenuItem("Wear")) move_item(p,i,1);
                    if(ImGui::MenuItem("Wield")) move_item(p,i,1);
                    if(ImGui::MenuItem("Item actions")) p.notice=it.name;
                    ImGui::EndPopup();
                }
                if(nested) ImGui::Unindent(ImGui::GetFontSize());
                ImGui::PopID();
            }
            ImGui::EndChild();
            if(ImGui::BeginDragDropTarget()) {
                if(const auto *data=ImGui::AcceptDragDropPayload("STUDIO_ITEM")) if(data->DataSize==sizeof(int)) move_item(p,*static_cast<const int*>(data->Data),panel);
                ImGui::EndDragDropTarget();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    toolbar(v,p);
    ImGui::Text("%s   Weight: %.2f kg",p.items[p.selected].name,p.items[p.selected].weight);
}
inline const std::vector<std::string> craft_categories={"All","Weapons","Ammo","Food","Chemicals","Electronics","Armor","Tools","Medical","Other","Practice"};
inline std::vector<std::string> subcategories(int category)
{
    std::vector<std::string> result={"All"};
    if(category==0) return result;
    for(const auto &r:recipes) if(r.category==craft_categories[category] && !immersion_studio::contains(result,r.subcategory)) result.emplace_back(r.subcategory);
    return result;
}
inline std::vector<int> visible_recipes(const state &p)
{
    std::vector<int> result;
    auto sub=subcategories(p.craft_category);
    for(int i=0;i<static_cast<int>(recipes.size());++i) {
        const auto &r=recipes[i];
        if(p.craft_category!=0&&craft_categories[p.craft_category]!=r.category) continue;
        if(p.craft_subcategory!=0&&sub[p.craft_subcategory]!=r.subcategory) continue;
        if(!matches(r.name,p.recipe_filter)) continue;
        result.push_back(i);
    }
    return result;
}
inline void craft_tabs(const char *id,const std::vector<std::string>& names,int &selected,bool &changed)
{
    ImGui::PushID(id);
    ImGui::BeginChild("tabs",ImVec2(0,ImGui::GetFrameHeightWithSpacing()*2),false,ImGuiWindowFlags_HorizontalScrollbar);
    for(int i=0;i<static_cast<int>(names.size());++i) {
        bool active=selected==i;
        if(active) ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if(ImGui::SmallButton(names[i].c_str())) { if(selected!=i) changed=true; selected=i; }
        if(active) ImGui::PopStyleColor();
        ImGui::SameLine();
    }
    ImGui::EndChild(); ImGui::PopID();
}
inline void crafting(const layout &v,state &p)
{
    bool changed=false;
    craft_tabs("category",craft_categories,p.craft_category,changed);
    if(changed) { p.craft_subcategory=0; p.batch=false; p.recipe_filter[0]=0; }
    craft_tabs("subcategory",subcategories(p.craft_category),p.craft_subcategory,changed);
    if(ImGui::Button("Filter")) ImGui::OpenPopup("recipe_search");
    if(ImGui::BeginPopup("recipe_search")) { ImGui::InputTextWithHint("##filter","Recipe name...",p.recipe_filter,sizeof(p.recipe_filter)); ImGui::EndPopup(); }
    ImGui::SameLine(); if(ImGui::Button("Reset")) { p.recipe_filter[0]=0; p.craft_category=p.craft_subcategory=0; }
    ImGui::SameLine(); ImGui::TextUnformatted(p.recipe_filter); ImGui::SameLine(); ImGui::TextUnformatted("You");
    auto list=visible_recipes(p);
    if(!list.empty()&&std::find(list.begin(),list.end(),p.recipe_index)==list.end()) p.recipe_index=list.front();
    const char *labels[]={"Recipes","Requirements","Recipe result"};
    const float height=std::max(60.f,ImGui::GetContentRegionAvail().y-ImGui::GetFrameHeightWithSpacing()*3);
    if(ImGui::BeginTable("crafting_panels",3,ImGuiTableFlags_BordersInnerV|ImGuiTableFlags_SizingStretchSame,ImVec2(0,height))) {
        for(int col=0;col<3;++col) { int k=v.at(col); ImGui::TableSetupColumn(labels[k],ImGuiTableColumnFlags_WidthStretch,v.weight(k)); }
        ImGui::TableHeadersRow(); ImGui::TableNextRow();
        for(int k=0;k<3;++k) {
            ImGui::TableSetColumnIndex(v.column(k)); ImGui::PushID(k);
            ImGui::BeginChild("panel",ImVec2(0,height-ImGui::GetFrameHeightWithSpacing()),true);
            if(list.empty()) { if(k==0) ImGui::TextUnformatted("No matching preview recipes"); }
            else if(k==0) {
                for(int i:list) {
                    ImGui::PushID(i); const auto &r=recipes[i]; bool selected=false;
                    std::string label=std::string(r.available?"+ ":"- ")+(p.batch?"2 x ":"")+r.name;
                    row(v,label.c_str(),r.id,r.color,p.recipe_index==i,immersion_studio::row_height(v,ImGui::GetFontSize(),1.8f),nullptr,selected);
                    if(selected) p.recipe_index=i;
                    ImGui::PopID();
                }
            } else {
                const auto &r=recipes[p.recipe_index];
                if(k==1) {
                    ImGui::TextUnformatted(r.name); ImGui::Separator();
                    ImGui::Text("Primary skill: %s",r.skill); ImGui::Text("Time to complete: %s",r.time);
                    ImGui::TextUnformatted("Tools required:"); ImGui::TextColored(ImVec4(.55f,.85f,.55f,1),"%s",r.tools);
                    ImGui::TextUnformatted("Components required:");
                    ImGui::TextColored(r.available?ImVec4(.55f,.85f,.55f,1):ImVec4(1,.45f,.45f,1),"%s",r.components);
                    if(!r.available&&ImGui::CollapsingHeader("Craft missing components")) button("Refresh candidates",p);
                } else {
                    if(ImGui::CollapsingHeader("BASE",ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::TextUnformatted(r.name); ImGui::TextWrapped("%s",r.description);
                        ImGui::Text("Category: %s",r.category);
                    }
                    if(ImGui::CollapsingHeader("DESCRIPTION",ImGuiTreeNodeFlags_DefaultOpen)) ImGui::TextWrapped("%s",r.description);
                    if(ImGui::CollapsingHeader("PROPERTIES",ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::Text("Crafting skill: %s",r.skill); ImGui::Text("Result: %d",p.batch?2:1);
                    }
                }
            }
            ImGui::EndChild(); ImGui::PopID();
        }
        ImGui::EndTable();
    }
    toolbar(v,p);
}
inline void npc_body(const layout &v,state &p)
{
    switch(p.tab) {
        case 0:
            ImGui::TextWrapped("Following you."); ImGui::TextUnformatted("Reading"); ImGui::Separator();
            for(auto s:{"Curious","Cautious","Reads during free time","Enjoys music"}) ImGui::TextUnformatted(s);
            ImGui::Separator(); ImGui::TextWrapped("Trusts you and considers you a reliable companion.");
            ImGui::TextUnformatted("Morale: 12"); ImGui::TextUnformatted("Not hungry"); ImGui::TextUnformatted("Not thirsty"); break;
        case 1:
            ImGui::TextUnformatted("Practical / theoretical");
            for(auto s:{"Survival: 3.2 / 4","Fabrication: 2.1 / 3","Melee: 1.8 / 2","Health care: 2.0 / 2","Mechanics: 1.0 / 1","Marksmanship: 2.5 / 3","Cooking: 3.0 / 3","Tailoring: 1.0 / 2"}) ImGui::TextUnformatted(s);
            break;
        case 2:
            if(ImGui::TreeNode("Avery Chen - Friend")) { ImGui::BulletText("Shared food"); ImGui::BulletText("Helped during combat"); ImGui::TreePop(); }
            if(ImGui::TreeNode("Jordan Lee - Acquaintance")) { ImGui::BulletText("Traded supplies"); ImGui::TreePop(); } break;
        case 3: ImGui::TextUnformatted("Generally well"); ImGui::TextWrapped("Use Examine wounds or Examine status for medical details."); break;
        case 4: {
            ImGui::TextUnformatted("Wielded"); bool clicked=false;
            row(v,"Baseball bat","bat",1,false,32,nullptr,clicked);
            ImGui::TextUnformatted("Inventory load: 42%"); break;
        }
        case 5:
            for(auto s:{"Talk","Trade","Examine wounds","Examine status","Change equipment","Give orders","Dismiss"}) if(ImGui::Selectable(s)) p.notice=std::string("Preview: ")+s;
            break;
    }
}
inline void mock_map(state &p,bool zone)
{
    ImGui::TextUnformatted(zone?"Zone view":"Construction planner");
    const float size=std::min(23.f,std::max(10.f,ImGui::GetContentRegionAvail().x/18));
    for(int y=0;y<10;++y) for(int x=0;x<14;++x) {
        if(x) ImGui::SameLine(0,1);
        const int i=y*14+x; ImGui::PushID(i);
        bool wall=((x==3||x==10)&&(y>=2&&y<=7))||((y==2||y==7)&&x>=3&&x<=10);
        ImVec4 c=wall?ImVec4(.34f,.34f,.34f,1):ImVec4(.16f,.21f,.15f,1);
        if(zone&&x>=5&&x<=8&&y>=3&&y<=5&&p.zones[0]) c=ImVec4(.18f,.34f,.5f,1);
        if(p.draft.count(i)) c=ImVec4(.55f,.42f,.17f,1);
        ImGui::PushStyleColor(ImGuiCol_Button,c);
        if(ImGui::Button("##tile",ImVec2(size,size))) { if(!p.draft.erase(i)) p.draft.insert(i); }
        ImGui::PopStyleColor(); ImGui::PopID();
    }
}
inline const char *residents[]={"Morgan Hayes","Avery Chen","Jordan Lee","Sam Rivera"};
inline void resident_details(state &p)
{
    ImGui::TextUnformatted(residents[p.resident]);
    ImGui::TextUnformatted("Health: 92 / 100");
    ImGui::TextUnformatted("Hunger: 12   Thirst: 8   Sleepiness: 0");
    ImGui::TextUnformatted(p.resident==0?"Reading":"Idle");
}
inline void camp_body(state &p)
{
    if(p.tab==0) {
        for(auto s:{"Residents: 4","Food supply: 32500 kcal","Water supply: Available","Residents working or on missions: 2","Residents available / idle: 2","Estimated food days at 2500 kcal/person: 3.2","Enabled blueprint zone tiles (including completed tiles): 12"}) ImGui::TextUnformatted(s);
        ImGui::Separator(); for(int i=0;i<4;++i) ImGui::Text("%s - %s",residents[i],i%2?"Idle":"Working");
        ImGui::Separator(); button("Native camp missions",p); return;
    }
    if(p.tab==2||p.tab==3) {
        bool zones=p.tab==3;
        ImGui::BeginChild("catalog",ImVec2(ImGui::GetContentRegionAvail().x*.29f,-ImGui::GetFrameHeightWithSpacing()*2),true);
        if(zones) {
            button("Native zone editor / add",p); if(ImGui::Button("Show all types")) for(bool &z:p.zones) z=true;
            const char *names[]={"Food stockpile","Tools stockpile","Construction blueprint"};
            for(int i=0;i<3;++i) ImGui::Checkbox(names[i],&p.zones[i]);
            ImGui::Separator();
            for(auto s:{"Kitchen storage","Workshop storage","East wall blueprint"}) if(ImGui::Selectable(s)) p.notice=s;
        } else {
            ImGui::InputTextWithHint("##search","Search construction...",p.catalog_filter,sizeof(p.catalog_filter));
            const char *names[]={"Wooden wall","Wooden door","Wooden floor","Window","Workbench","Fence"};
            if(ImGui::TreeNodeEx("Construction",ImGuiTreeNodeFlags_DefaultOpen)) {
                for(int i=0;i<6;++i) if(matches(names[i],p.catalog_filter)&&ImGui::Selectable(names[i],p.construction==i)) p.construction=i;
                ImGui::TreePop();
            }
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("planner",ImVec2(0,-ImGui::GetFrameHeightWithSpacing()*2),true);
        if(!zones) {
            const char *modes[]={"Single","Line","Rectangle outline","Fill"};
            for(int i=0;i<4;++i) { if(i) same_if_fits(modes[i]); ImGui::RadioButton(modes[i],&p.placement,i); }
        }
        mock_map(p,zones);
        ImGui::EndChild();
        ImGui::Text("%zu planned tiles",p.draft.size()); ImGui::SameLine();
        if(button(zones?"Confirm zone":"Confirm blueprint",p)) p.draft.clear();
        ImGui::SameLine(); if(button("Discard draft",p)) p.draft.clear();
        return;
    }
    if(p.tab==4) {
        ImGui::Checkbox("Priority matrix",&p.matrix);
        if(p.matrix) {
            if(ImGui::BeginTable("matrix",6,ImGuiTableFlags_Borders|ImGuiTableFlags_SizingStretchSame)) {
                for(auto s:{"Resident","Construction","Crafting","Farming","Sorting","Repair"}) ImGui::TableSetupColumn(s);
                ImGui::TableHeadersRow();
                for(int i=0;i<4;++i) { ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(residents[i]);
                    for(int j=0;j<5;++j) { ImGui::TableNextColumn(); ImGui::PushID(i*5+j); ImGui::SetNextItemWidth(-1); ImGui::SliderInt("##priority",&p.priority[i][j],0,5); ImGui::PopID(); } }
                ImGui::EndTable();
            }
            return;
        }
    }
    if(ImGui::BeginTable("residents",2,ImGuiTableFlags_BordersInnerV|ImGuiTableFlags_Resizable)) {
        ImGui::TableNextColumn(); ImGui::BeginChild("resident_list");
        for(int i=0;i<4;++i) if(ImGui::Selectable(residents[i],p.resident==i)) p.resident=i;
        ImGui::EndChild(); ImGui::TableNextColumn(); ImGui::BeginChild("resident_details");
        resident_details(p); ImGui::Separator();
        if(p.tab==1) {
            for(auto name:{"Head","Torso","Left arm","Right arm","Left leg","Right leg"}) { ImGui::Text("%-12s 80/84",name); ImGui::SameLine(); ImGui::TextColored(ImVec4(.35f,.85f,.18f,1),"||||."); }
            button("Assign residents",p);
        } else if(p.tab==4) {
            ImGui::TextUnformatted("Work priorities");
            const char *jobs[]={"Construction","Crafting","Farming","Sorting","Repair"};
            for(int j=0;j<5;++j) ImGui::SliderInt(jobs[j],&p.priority[p.resident][j],0,5);
        } else if(p.tab==5) {
            ImGui::Checkbox("Use individual hourly schedule",&p.hourly); ImGui::Checkbox("Read skill books during idle time",&p.study);
            if(p.hourly) {
                if(ImGui::Button("Day shift template")) for(int h=0;h<24;++h) p.hours[h]=h>=8&&h<17?1:0;
                ImGui::SameLine(); if(ImGui::Button("Night shift template")) for(int h=0;h<24;++h) p.hours[h]=h>=20||h<5?1:0;
                const char *names[]={"Free","Work","Study"};
                for(int h=0;h<24;++h) {
                    if(h%4) { ImGui::SameLine(); }
                    ImGui::PushID(h);
                    std::string label=std::to_string(h)+": "+names[p.hours[h]];
                    if(ImGui::Button(label.c_str(),ImVec2(85,0))) p.hours[h]=(p.hours[h]+1)%3;
                    ImGui::PopID();
                }
            }
        } else if(p.tab==6) {
            button("Assign craft",p); button("Assign craft at nearby workbench",p);
            ImGui::InputTextWithHint("##recipe","Search known recipes...",p.recipe_filter,sizeof(p.recipe_filter));
            button("Refresh known recipes",p);
            for(int i=0;i<static_cast<int>(recipes.size());++i) if(matches(recipes[i].name,p.recipe_filter)&&ImGui::Selectable(recipes[i].name,p.production==i)) p.production=i;
            button("Queue production order",p); ImGui::SameLine(); button("Cancel order",p);
        }
        ImGui::EndChild(); ImGui::EndTable();
    }
}
inline void tabs(const layout &v,state &p)
{
    const auto &names=immersion_studio::components(v.menu);
    bool npc=v.menu=="npc";
    ImGui::TextUnformatted(npc?"Morgan Hayes":"Riverside shelter");
    if(npc) { ImGui::SameLine(); button("Classic (F8)",p); ImGui::SameLine(); button("Close",p); ImGui::Separator(); }
    for(int col=0;col<static_cast<int>(names.size());++col) {
        const int i=v.at(col); auto label=title(names[i]); if(col) same_if_fits(label.c_str());
        bool selected=p.tab==i;
        if(selected) ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if(ImGui::Button(label.c_str())) { p.tab=i; p.draft.clear(); }
        if(selected) ImGui::PopStyleColor();
    }
    if(!npc) { button("Vanilla board (F8)",p); ImGui::SameLine(); button("Close",p); }
    ImGui::Separator(); ImGui::BeginChild("tab_body");
    if(npc) npc_body(v,p); else camp_body(p);
    ImGui::EndChild();
}
inline void draw(const layout &v,state &p)
{
    immersion_studio::font(v);
    if(v.menu=="inventory") inventory(v,p);
    else if(v.menu=="crafting") crafting(v,p);
    else tabs(v,p);
}
}
