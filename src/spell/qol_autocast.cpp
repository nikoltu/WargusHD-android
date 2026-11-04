//       _________ __                 __
//      /   _____//  |_____________ _/  |______     ____  __ __  ______
//      \_____  \\   __\_  __ \__  \\   __\__  \   / ___\|  |  \/  ___/
//      /        \|  |  |  | \// __ \|  |  / __ \_/ /_/  >  |  /\___ |
//     /_______  /|__|  |__|  (____  /__| (____  /\___  /|____//____  >
//             \/                  \/          \//_____/            \/
//  ______________________                           ______________________
//                        T H E   W A R   B E G I N S
//         Stratagus - A free fantasy real time strategy game engine
//
/**@name qol_autocast.cpp - The QoL mod's autocast for a person's casters (QOL-AUTOCAST). */
//
//      This program is free software; you can redistribute it and/or modify
//      it under the terms of the GNU General Public License as published by
//      the Free Software Foundation; only version 2 of the License.
//
//      This program is distributed in the hope that it will be useful,
//      but WITHOUT ANY WARRANTY; without even the implied warranty of
//      MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//      GNU General Public License for more details.
//

#include "stratagus.h"

#include "qol_autocast.h"

#include "mods.h"
#include "player.h"
#include "settings.h"
#include "spells.h"
#include "unit.h"
#include "unittype.h"
#include "wc2ai.h"

#include <algorithm>
#include <array>

/// Owner decision 102 (2026-11-04): the 9 spells, their autocast cooldown and start state. The two
/// extra target rules (U1_AUTOCAST_RULES.md) live here, not in spells.lua: the computer reads the
/// scripts' autocast blocks too, and the base game must not change.
static constexpr std::array<QolAutoCastSpell, 9> QolSpells{{
	// ident, cooldown s, start on, combat only, allies only
	{"spell-healing", 2, true, false, false},
	{"spell-exorcism", 2, false, false, false},
	{"spell-raise-dead", 3, true, false, false},
	{"spell-slow", 4, false, true, false},
	{"spell-haste", 4, false, false, false},
	{"spell-bloodlust", 4, false, false, false},
	{"spell-flame-shield", 5, false, false, true},
	{"spell-death-coil", 6, false, false, false},
	{"spell-unholy-armor", 8, false, false, false},
}};

bool QolAutoCastOn()
{
	return ModsFeature("autocast");
}

const QolAutoCastSpell *QolAutoCastFind(std::string_view ident)
{
	for (const QolAutoCastSpell &spell : QolSpells) {
		if (spell.Ident == ident) {
			return &spell;
		}
	}
	return nullptr;
}

bool QolMayAutoCast(bool personOwned, const SpellType &spell)
{
	if (wc2ai::UnitMayAutoCast(personOwned)) {
		return true;
	}
	return QolAutoCastOn() && QolAutoCastFind(spell.Ident) != nullptr;
}

int QolAutoCastCoolDown(const SpellType &spell)
{
	const QolAutoCastSpell *entry = QolAutoCastFind(spell.Ident);
	return entry ? entry->CoolDownSeconds * CYCLES_PER_SECOND : 0;
}

void QolAutoCastInitUnit(CUnit &unit)
{
	if (!QolAutoCastOn() || unit.Player == nullptr || unit.Player->Type != PlayerTypes::PlayerPerson) {
		return;
	}
	const size_t count = std::min({SpellTypeTable.size(), unit.AutoCastSpell.size(), unit.Type->CanCastSpell.size()});
	for (size_t i = 0; i < count; ++i) {
		const QolAutoCastSpell *entry = QolAutoCastFind(SpellTypeTable[i]->Ident);
		if (entry != nullptr && entry->StartOn && unit.Type->CanCastSpell[i]) {
			unit.AutoCastSpell[i] = true;
		}
	}
}

/// Does this unit of this player hold the spell (own unit, a caster of it)?
static bool QolHolds(const CUnit &unit, const CPlayer &player, int spellId)
{
	return unit.Player == &player && spellId >= 0 && static_cast<size_t>(spellId) < unit.AutoCastSpell.size()
	       && static_cast<size_t>(spellId) < unit.Type->CanCastSpell.size() && unit.Type->CanCastSpell[spellId];
}

int QolAutoCastToggleState(const std::vector<CUnit *> &units, const CPlayer &player, int spellId)
{
	for (const CUnit *unit : units) {
		if (QolHolds(*unit, player, spellId)) {
			return unit->AutoCastSpell[spellId] ? 0 : 1;
		}
	}
	return -1;
}

std::vector<CUnit *> QolAutoCastHolders(const std::vector<CUnit *> &units, const CPlayer &player, int spellId)
{
	std::vector<CUnit *> holders;
	for (CUnit *unit : units) {
		if (QolHolds(*unit, player, spellId)) {
			holders.push_back(unit);
		}
	}
	return holders;
}
