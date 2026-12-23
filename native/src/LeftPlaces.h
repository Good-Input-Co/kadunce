/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

namespace Kadunce
{
// KWin remembers where each window stood with every set of displays, and puts
// it back there as that set returns, unless a person has moved it since. A
// place Kadunce kept a window out of sight is remembered so too, and nobody
// brings it back once Kadunce is gone. Has KWin count every window as moved
// since, so each stays where it is given back.
void forgetLeftPlaces();
// Windows given back to one and the same spot, as those opened as cards are,
// step down from it in turn, so the title bar of each can be reached.
void stepApart();
}
