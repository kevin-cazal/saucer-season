/*
 * web_joystick.c - Browser port of CSFML: controllers (Gamepad API).
 */
#include "csfml_web.h"

#include <emscripten/html5.h>

#define AXIS_RANGE 100.0f /* SFML reports axes from -100 to 100. */

/* Reads one controller; false when it is absent. */
static sfBool read_pad(unsigned joystick, EmscriptenGamepadEvent *pad)
{
    if ((int)joystick >= emscripten_get_num_gamepads()) {
        return sfFalse;
    }
    return emscripten_get_gamepad_status((int)joystick, pad) ==
               EMSCRIPTEN_RESULT_SUCCESS &&
           pad->connected;
}

void sfJoystick_update(void)
{
    emscripten_sample_gamepad_data();
}

sfBool sfJoystick_isConnected(unsigned joystick)
{
    EmscriptenGamepadEvent pad;

    return read_pad(joystick, &pad);
}

unsigned sfJoystick_getButtonCount(unsigned joystick)
{
    EmscriptenGamepadEvent pad;

    if (!read_pad(joystick, &pad) || pad.numButtons < 0) {
        return 0;
    }
    return (unsigned)pad.numButtons;
}

sfBool sfJoystick_isButtonPressed(unsigned joystick, unsigned button)
{
    EmscriptenGamepadEvent pad;

    return read_pad(joystick, &pad) && (int)button < pad.numButtons &&
           pad.digitalButton[button];
}

float sfJoystick_getAxisPosition(unsigned joystick, sfJoystickAxis axis)
{
    EmscriptenGamepadEvent pad;

    if (!read_pad(joystick, &pad) || (int)axis >= pad.numAxes) {
        return 0.0f;
    }
    return (float)pad.axis[axis] * AXIS_RANGE;
}
