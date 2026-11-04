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
/**@name test_qol_autocast.cpp - The QoL mod's autocast for a person's casters (QOL-AUTOCAST). */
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


#include <doctest.h>

#include "stratagus.h"

#include "mods.h"
#include "player.h"
#include "qol_autocast.h"
#include "settings.h"
#include "spells.h"
#include "unit.h"
#include "unittype.h"

#include <fstream>
#include <string>

namespace
{

/// A mods directory with the mod "qol"; its defs/features.json switches the autocast on or not.
/// The mod is enabled for the test and everything is put back when it ends.
struct QolModFixture
{
	fs::path root;

	explicit QolModFixture(const std::string &features)
	{
		root = fs::temp_directory_path() / "stratagus_test_qol";
		fs::remove_all(root);
		fs::create_directories(root / "qol" / "defs");
		std::ofstream(root / "qol" / "defs" / "features.json", std::ios::binary) << features;
		ModsSetRoot(root);
		ModsSetEnabled({"qol"});
	}

	~QolModFixture()
	{
		ModsSetEnabled({});
		ModsSetRoot({});
		std::error_code ec;
		fs::remove_all(root, ec);
	}
};

const char *const QolNine[] = {"spell-healing", "spell-exorcism", "spell-raise-dead", "spell-slow", "spell-haste",
                               "spell-bloodlust", "spell-flame-shield", "spell-death-coil", "spell-unholy-armor"};
const char *const QolLeftOut[] = {"spell-polymorph", "spell-blizzard", "spell-death-and-decay", "spell-runes",
                                  "spell-invisibility", "spell-holy-vision", "spell-eye-of-vision",
                                  "spell-whirlwind", "spell-suicide-bomber"};

} // namespace

TEST_CASE("qol autocast: with no mod a person never autocasts, the computer does")
{
	const SpellType heal(0, "spell-healing");
	CHECK_FALSE(QolAutoCastOn());
	CHECK_FALSE(QolMayAutoCast(true, heal));
	CHECK(QolMayAutoCast(false, heal));
}

TEST_CASE("qol autocast: a mod that does not switch the feature on changes nothing")
{
	QolModFixture mod(R"({"autocast": false, "other": true})");
	const SpellType heal(0, "spell-healing");
	CHECK(ModsFeature("other"));
	CHECK_FALSE(ModsFeature("autocast"));
	CHECK_FALSE(QolAutoCastOn());
	CHECK_FALSE(QolMayAutoCast(true, heal));
}

TEST_CASE("qol autocast: with the mod a person autocasts the 9 spells only")
{
	QolModFixture mod(R"({"autocast": true})");
	CHECK(QolAutoCastOn());
	for (const char *ident : QolNine) {
		const SpellType spell(0, ident);
		CHECK_MESSAGE(QolMayAutoCast(true, spell), ident);
	}
	for (const char *ident : QolLeftOut) {
		const SpellType spell(0, ident);
		CHECK_FALSE_MESSAGE(QolMayAutoCast(true, spell), ident);
	}
}

TEST_CASE("qol autocast: the feature goes with the mod")
{
	{
		QolModFixture mod(R"({"autocast": true})");
		CHECK(QolAutoCastOn());
	}
	CHECK_FALSE(QolAutoCastOn());
}

TEST_CASE("qol autocast: cooldowns are game cycles, start state and target rules as decided")
{
	const SpellType heal(0, "spell-healing");
	const SpellType armor(0, "spell-unholy-armor");
	const SpellType poly(0, "spell-polymorph");
	CHECK(QolAutoCastCoolDown(heal) == 2 * CYCLES_PER_SECOND);
	CHECK(QolAutoCastCoolDown(armor) == 8 * CYCLES_PER_SECOND);
	CHECK(QolAutoCastCoolDown(poly) == 0);

	CHECK(QolAutoCastFind("spell-healing")->StartOn);
	CHECK(QolAutoCastFind("spell-raise-dead")->StartOn);
	CHECK_FALSE(QolAutoCastFind("spell-exorcism")->StartOn);
	CHECK(QolAutoCastFind("spell-slow")->CombatOnly);
	CHECK(QolAutoCastFind("spell-flame-shield")->AlliesOnly);
	CHECK_FALSE(QolAutoCastFind("spell-healing")->AlliesOnly);
	CHECK(QolAutoCastFind("spell-polymorph") == nullptr);
}

TEST_CASE("qol autocast: a person's new caster starts with Healing on, only with the mod")
{
	// A spell table of three: Healing, Exorcism, Holy Vision (a Cleric's spells); put back at the end.
	std::vector<std::unique_ptr<SpellType>> saved;
	saved.swap(SpellTypeTable);
	SpellTypeTable.push_back(std::make_unique<SpellType>(0, "spell-healing"));
	SpellTypeTable.push_back(std::make_unique<SpellType>(1, "spell-exorcism"));
	SpellTypeTable.push_back(std::make_unique<SpellType>(2, "spell-holy-vision"));

	CUnitType cleric;
	cleric.CanCastSpell = {1, 1, 1};
	CPlayer person;
	person.Type = PlayerTypes::PlayerPerson;
	CPlayer computer;
	computer.Type = PlayerTypes::PlayerComputer;
	CUnit unit;
	unit.Type = &cleric;
	unit.Player = &person;
	unit.AutoCastSpell.assign(3, false);

	QolAutoCastInitUnit(unit); // no mod
	CHECK(unit.AutoCastSpell == std::vector<bool>{false, false, false});

	{
		QolModFixture mod(R"({"autocast": true})");
		QolAutoCastInitUnit(unit);
		CHECK(unit.AutoCastSpell == std::vector<bool>{true, false, false});

		unit.AutoCastSpell.assign(3, false);
		unit.Player = &computer; // the computer's casters are not touched
		QolAutoCastInitUnit(unit);
		CHECK(unit.AutoCastSpell == std::vector<bool>{false, false, false});
	}

	SpellTypeTable.swap(saved);
}

TEST_CASE("qol autocast: a group toggle gives every holder the opposite of the first holder's state")
{
	std::vector<std::unique_ptr<SpellType>> saved;
	saved.swap(SpellTypeTable);
	SpellTypeTable.push_back(std::make_unique<SpellType>(0, "spell-healing"));

	CUnitType cleric;
	cleric.CanCastSpell = {1};
	CUnitType footman;
	CPlayer me;
	CPlayer other;
	CUnit a;
	CUnit b;
	CUnit soldier;
	CUnit foreign;
	for (CUnit *unit : {&a, &b, &soldier, &foreign}) {
		unit->Type = &cleric;
		unit->Player = &me;
		unit->AutoCastSpell.assign(1, false);
	}
	soldier.Type = &footman;
	soldier.AutoCastSpell.clear();
	foreign.Player = &other;
	b.AutoCastSpell[0] = true;

	// a footman first does not decide; the first holder (a, off) does: all go on
	const std::vector<CUnit *> selection{&soldier, &a, &b, &foreign};
	CHECK(QolAutoCastToggleState(selection, me, 0) == 1);
	CHECK(QolAutoCastHolders(selection, me, 0) == std::vector<CUnit *>{&a, &b});

	a.AutoCastSpell[0] = true;
	CHECK(QolAutoCastToggleState(selection, me, 0) == 0);

	// nobody of the player holds it, or a spell id out of range
	CHECK(QolAutoCastToggleState({&soldier, &foreign}, me, 0) == -1);
	CHECK(QolAutoCastToggleState(selection, me, 5) == -1);
	CHECK(QolAutoCastToggleState(selection, me, -1) == -1);

	SpellTypeTable.swap(saved);
}
