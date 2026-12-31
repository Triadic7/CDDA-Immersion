#pragma once
#ifndef CATA_SRC_IMMERSION_INVENTORY_TREE_H
#define CATA_SRC_IMMERSION_INVENTORY_TREE_H

namespace immersion_inventory
{
// Existing persisted category/flat modes keep their values; old default 0 now
// uses the simpler view. Advanced pocket view is a new explicit choice.
constexpr int containers_view = 0;
constexpr int categories_view = 1;
constexpr int flat_view = 2;
constexpr int pockets_view = 3;

// Project the existing backing tree without changing real item identities or
// pocket indices. Storage gear headers have pocket_index == -2 and stay visible.
template<typename Rows>
bool hidden_pocket( const Rows &rows, int index, int mode )
{
    return mode != pockets_view && rows[index].pocket_index >= 0;
}

template<typename Rows>
int shown_parent( const Rows &rows, int index, int mode )
{
    int parent = rows[index].parent;
    while( parent >= 0 && hidden_pocket( rows, parent, mode ) ) {
        parent = rows[parent].parent;
    }
    return parent;
}

template<typename Rows>
int shown_depth( const Rows &rows, int index, int mode )
{
    int depth = 0;
    for( int parent = shown_parent( rows, index, mode ); parent >= 0;
         parent = shown_parent( rows, parent, mode ) ) {
        ++depth;
    }
    return depth;
}

template<typename Rows>
bool ancestors_open( const Rows &rows, int index, int mode )
{
    for( int parent = shown_parent( rows, index, mode ); parent >= 0;
         parent = shown_parent( rows, parent, mode ) ) {
        if( !rows[parent].open ) {
            return false;
        }
    }
    return true;
}

template<typename Rows>
bool has_shown_children( const Rows &rows, int index, int mode )
{
    for( int child = index + 1; child < static_cast<int>( rows.size() ) &&
         rows[child].depth > rows[index].depth; ++child ) {
        if( !hidden_pocket( rows, child, mode ) && shown_parent( rows, child, mode ) == index ) {
            return true;
        }
    }
    return false;
}
} // namespace immersion_inventory
#endif
