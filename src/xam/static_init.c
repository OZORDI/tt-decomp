/**
 * static_init.c - empty; can leave the build
 *
 * What was here is not part of XAM. 0x82238D60 returns the registry of network
 * message types, and 0x8257F628, 0x8257F6A0 ... 0x82581770 register the types.
 * They are netMessageTypeRegistry::Get and the netMessageType objects in
 * src/game/network/pong_net_message_pool.hpp and pong_net_message_registry.cpp.
 */

#include "xam/static_init.h"

typedef int static_init_is_empty;   /* C wants at least one declaration */
