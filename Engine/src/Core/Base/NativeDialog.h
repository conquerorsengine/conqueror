#pragma once

#include "Core/Base/Base.h"

namespace Conqueror
{
    // 375: while the system's file dialog (NFD) is open, the application's window events are processed. While the GTK dialog waited in its
    // own loop, the editor's window used to receive no events and did not answer the compositor's liveness ping: GNOME said
    // "ConquerorEngine is not responding" after a second or two. Pump is called often from the dialog's loop: the events are processed
    // (the ping is answered), since the dialog is modal the key / mouse input going to the editor is dropped, and a resize or close
    // request is applied when the dialog closes
    namespace NativeDialog
    {
        // Given to NFD_SetEventPump; if it returns non-zero the open dialog is cancelled (test: CQ_NATIVE_DIALOG_TEST_CANCEL_MS)
        CQ_API int Pump(void* user);
        // Is a dialog open now (Pump was called, the main loop has not been returned to)
        CQ_API bool Active();
        // The last closed dialog: how long it stayed open, how many times the events were processed and the longest time between
        // two passes (seconds; test / diagnosis)
        struct Stats
        {
            uint32_t Dialogs = 0;
            double Seconds = 0.0;
            uint64_t Pumps = 0;
            double MaxGap = 0.0;
        };
        CQ_API Stats LastStats();
    }
}
