#pragma once
#ifndef CATA_SRC_IMMERSION_HUMANITY_H
#define CATA_SRC_IMMERSION_HUMANITY_H

#include "calendar.h"
#include "immersion_humanity_policy.h"
#include "npc.h"
#include "options.h"

namespace immersion_humanity
{
inline constexpr const char *ledger_key = "imm_humanity_ledger";

inline bool real_active( const npc &n )
{
    return n.is_active() && n.getID().is_valid() && !n.is_fake() &&
           !n.is_hallucination() && !n.is_dead();
}
inline ledger load( const npc &n )
{
    const diag_value *saved = n.maybe_get_value( ledger_key );
    return saved && saved->is_str() ? decode( saved->str() ) : ledger{};
}
// The existing creature variable serializer persists this field in old and new saves.
inline bool record( npc &observer, const npc &other, event_kind kind, int delta, int cooldown )
{
    if( ( !get_option<bool>( "IMM_LIVING_WORLD" ) && !get_option<bool>( "IMM_NPC_AUTONOMY" ) ) ||
        !real_active( observer ) ||
        !other.getID().is_valid() || other.is_fake() || other.is_hallucination() ||
        observer.getID() == other.getID() ) {
        return false;
    }
    ledger entries = load( observer );
    if( !remember( entries, other.getID().get_value(), to_turn<int>( calendar::turn ),
                   kind, delta, cooldown ) ) {
        return false;
    }
    observer.set_value( ledger_key, encode( entries ) );
    return true;
}
} // namespace immersion_humanity
#endif
