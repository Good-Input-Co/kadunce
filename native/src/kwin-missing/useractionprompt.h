/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
// KWin installs useractions.h but not this header, which it includes for one
// argument of a function Kadunce never calls. Where KWin does install its own,
// that one is found first, beside useractions.h.
namespace KWin
{
class UserActionPrompt
{
public:
    enum class Prompt {
        NoBorder,
        FullScreen,
    };
};
}
