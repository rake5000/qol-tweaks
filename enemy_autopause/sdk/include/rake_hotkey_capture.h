#pragma once
#include <stdint.h>
/* Shared settings input: the QOL WndProc hook is the sole keyboard dispatcher.
   Optional, versioned interfaces preserve compatibility with older modules. */
#define R5K_HOTKEY_CAPTURE_INTERFACE "Rake5000.Settings.GameplayHotkeyCapture"
#define R5K_HOTKEY_DISPATCH_INTERFACE "Rake5000.Settings.HotkeyDispatcher"
typedef struct R5K_HotkeyCapture {
    uint32_t structSize;
    int (*active)(void);
    int (*message)(unsigned message,unsigned key);
    void (*cancel)(void);
} R5K_HotkeyCapture;
