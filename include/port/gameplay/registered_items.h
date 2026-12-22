#ifndef POKEPLATINUM_PORT_GAMEPLAY_REGISTERED_ITEMS_H
#define POKEPLATINUM_PORT_GAMEPLAY_REGISTERED_ITEMS_H

#include <nitro/types.h>

#include "field/field_system_decl.h"
#include "port/gameplay/run_config.h"

#include "bag.h"

// multipleRegisteredItems: more than one key item on Y.

#define REGISTERED_ITEMS_MAX (REGISTERED_ITEMS_EXTRA_MAX + 1)

// Fills items (REGISTERED_ITEMS_MAX entries) in registration order and returns their number.
int RegisteredItems_Get(Bag *bag, u16 *items);
BOOL RegisteredItems_Contains(const Bag *bag, u16 item);
void RegisteredItems_Add(Bag *bag, u16 item);
void RegisteredItems_Remove(Bag *bag, u16 item);

// Opens the item menu when more than one item is registered.
BOOL RegisteredItems_TryOpenMenu(FieldSystem *fieldSystem);
// The item chosen in the menu, once; ITEM_NONE when there is none.
u16 RegisteredItems_TakePicked(void);

#endif
