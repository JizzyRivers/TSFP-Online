/* only in test builds: buttons put in by the test driver (tools/drive.py) through the debugger, as if they came from the first controller */
#include "actors.h"
#include "../b/pad.h"
#include "online.h"

struct { int buttons, updates; } online_testPad = { 0, 0 };

void online_padHook(Pad *pad, int index)
{
    if (index == 0 && online_testPad.updates > 0) {
        online_testPad.updates--;
        pad->unk0C |= online_testPad.buttons;
        pad->buttons = pad->unk0C & ~pad->unk08;
        pad->buttonsPressed = pad->unk08 & ~pad->unk0C;
    }
}
