/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
// KWin installs useractions.h but not this generated header, which it includes
// for a private member of a dialog Kadunce never touches. Where KWin does
// install its own, that one is found first, beside useractions.h.
namespace Ui
{
class ShortcutDialog
{
};
}
