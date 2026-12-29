/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QPointF>

namespace Kadunce
{

// Keys that float over the apps (EffectFloatingKeys.cpp).

// Whether the keys on screen float, and so take no room.
[[nodiscard]] bool keysFloat();
// Whether this point is on the keys, docked or floating.
[[nodiscard]] bool pointOnKeys(const QPointF &point);
// Whether a field still holds the text, though the keys may be down.
[[nodiscard]] bool fieldHoldsText();

} // namespace Kadunce
