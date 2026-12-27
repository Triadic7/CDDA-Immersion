#pragma once
#ifndef CATA_SRC_IMMERSION_INVENTORY_UTILS_H
#define CATA_SRC_IMMERSION_INVENTORY_UTILS_H

#include "item.h"
#include "item_pocket.h"
#include "flag.h"

namespace immersion_inventory
{
// Corpse clothing/loot is in a forbidden CONTAINER to disallow *insertion*.
// Unlike dissectable CORPSE pockets, ordinary death drops must be removable.
inline bool can_loot_pocket( const item &parent, const item_pocket &pocket )
{
    return !pocket.sealed() && pocket.is_standard_type() &&
           ( !pocket.is_forbidden() ||
             ( parent.has_flag( flag_id( "CORPSE" ) ) && pocket.is_type( pocket_type::CONTAINER ) ) );
}

// Native insertion's -1 remains unchanged; automatic Immersion insertion is separate.
constexpr int automatic_pocket = -2;
} // namespace immersion_inventory
#endif
