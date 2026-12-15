/*
 * Steam Deck: the controller drives the launcher's mouse pointer.
 *
 * In Gaming Mode Steam gives a non-Steam game a gamepad, and its default Deck layout makes
 * the right trackpad a right stick, so the launcher (a desktop window) gets no pointer from
 * the trackpad. PadCursor reads the gamepad through the bundled SDL3 (loaded at run time)
 * and moves the pointer with either stick; A, or pressing a stick or the trackpad, clicks;
 * B is Escape; the D-pad scrolls. Nothing happens without a gamepad or SDL3.
 */
#pragma once

class QObject;

namespace PadCursor {
void start( QObject *parent );	/* poll the gamepad from now on (no-op when SDL3 can't load) */
void stop();					/* release SDL before the process execs the game */
}
