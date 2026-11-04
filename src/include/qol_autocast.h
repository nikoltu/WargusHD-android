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
/**@name qol_autocast.h - The QoL mod's autocast for a person's casters (QOL-AUTOCAST). */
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

#ifndef QOL_AUTOCAST_H
#define QOL_AUTOCAST_H

#include <string_view>
#include <vector>

struct SDL_Rect;
class CPlayer;
class CUnit;
class SpellType;

// The original has no autocast for a person (DECODE_B11_ROUND2 4): with no mod that is kept. The QoL
// mod (defs/features.json "autocast") lets a person's casters autocast 9 spells, each with its own
// autocast-only cooldown (owner decision 102, spec .wargushd/design/qol/AUTOCAST_SPEC.md).

/// One of the spells a person's caster may autocast while the QoL mod is on
struct QolAutoCastSpell
{
	std::string_view Ident;
	int CoolDownSeconds; /// game seconds; autocast only, a manual cast neither waits nor starts it
	bool StartOn;        /// on for a newly made caster
	bool CombatOnly;     /// cast only while an enemy is near (U1 F1: Slow)
	bool AlliesOnly;     /// targets only own and allied units (U1 F2: Flame Shield)
};

/// True while an enabled mod switches the QoL autocast on
extern bool QolAutoCastOn();
/// The QoL entry of a spell, nullptr if it is not one of the 9
extern const QolAutoCastSpell *QolAutoCastFind(std::string_view ident);
/// May a unit of this owner autocast this spell? The computer always; a person only with the QoL mod
extern bool QolMayAutoCast(bool personOwned, const SpellType &spell);
/// The autocast cooldown of a spell in game cycles, 0 if it is not one of the 9
extern int QolAutoCastCoolDown(const SpellType &spell);
/// Switch the start-on spells on for a person's caster (QoL mod only)
extern void QolAutoCastInitUnit(CUnit &unit);

/// Group toggle (owner decision 102.6): the new state for every selected holder of the spell - the
/// opposite of the first holder's state; -1 if no unit of the player holds it
extern int QolAutoCastToggleState(const std::vector<CUnit *> &units, const CPlayer &player, int spellId);
/// The units of the player among `units` that hold the spell
extern std::vector<CUnit *> QolAutoCastHolders(const std::vector<CUnit *> &units, const CPlayer &player, int spellId);

/// Draw over a command button (screen rectangle): the running frame and the sparks if autocast is
/// on, the cooldown sector while coolLeft > 0, the hold ring if ringProgress >= 0 (0..1000)
extern void QolDrawAutoCastOverlay(const SDL_Rect &cell, bool on, int coolLeft, int coolTotal, int ringProgress);
/// Draw the overlay of a command button from the selection's state (botpanel.cpp); nothing if the
/// button may not switch autocast
extern void QolDrawButtonOverlay(int button, const SDL_Rect &cell);

#endif // QOL_AUTOCAST_H
