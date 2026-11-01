// ========================================
// USB HID to XT Scancode Conversion Table
// ========================================
// ref1: adafruit_hid/keycode.py
// ref2: https://www.scs.stanford.edu/10wi-cs140/pintos/specs/kbd/scancodes-9.html
// ref3: https://kbdlayout.info/kbdusx/scancodes?arrangement=ANSI104

#ifndef USB_TO_XT_SCANCODES_H
#define USB_TO_XT_SCANCODES_H

typedef struct { const char *d[2]; } usb_to_xt;

static const usb_to_xt conversion[] = {
    [ 53] = { "\x29"          , "\xa9"           }, // ` ~
    [ 30] = { "\x02"          , "\x82"           }, // 1 !
    [ 31] = { "\x03"          , "\x83"           }, // 2 @
    [ 32] = { "\x04"          , "\x84"           }, // 3 #
    [ 33] = { "\x05"          , "\x85"           }, // 4 $
    [ 34] = { "\x06"          , "\x86"           }, // 5 %
    [ 35] = { "\x07"          , "\x87"           }, // 6 ^
    [ 36] = { "\x08"          , "\x88"           }, // 7 &
    [ 37] = { "\x09"          , "\x89"           }, // 8 *
    [ 38] = { "\x0a"          , "\x8a"           }, // 9 (
    [ 39] = { "\x0b"          , "\x8b"           }, // 0 )
    [ 45] = { "\x0c"          , "\x8c"           }, // - _
    [ 46] = { "\x0d"          , "\x8d"           }, // = +
    [ 42] = { "\x0e"          , "\x8e"           }, // Backspace
    [ 43] = { "\x0f"          , "\x8f"           }, // Tab
    [ 20] = { "\x10"          , "\x90"           }, // Q
    [ 26] = { "\x11"          , "\x91"           }, // W
    [  8] = { "\x12"          , "\x92"           }, // E
    [ 21] = { "\x13"          , "\x93"           }, // R
    [ 23] = { "\x14"          , "\x94"           }, // T
    [ 28] = { "\x15"          , "\x95"           }, // Y
    [ 24] = { "\x16"          , "\x96"           }, // U
    [ 12] = { "\x17"          , "\x97"           }, // I
    [ 18] = { "\x18"          , "\x98"           }, // O
    [ 19] = { "\x19"          , "\x99"           }, // P
    [ 47] = { "\x1a"          , "\x9a"           }, // [ {
    [ 48] = { "\x1b"          , "\x9b"           }, // ] }
    [ 49] = { "\x2b"          , "\xab"           }, // \\ |
    [ 57] = { "\x3a"          , "\xba"           }, // CapsLock
    [  4] = { "\x1e"          , "\x9e"           }, // A
    [ 22] = { "\x1f"          , "\x9f"           }, // S
    [  7] = { "\x20"          , "\xa0"           }, // D
    [  9] = { "\x21"          , "\xa1"           }, // F
    [ 10] = { "\x22"          , "\xa2"           }, // G
    [ 11] = { "\x23"          , "\xa3"           }, // H
    [ 13] = { "\x24"          , "\xa4"           }, // J
    [ 14] = { "\x25"          , "\xa5"           }, // K
    [ 15] = { "\x26"          , "\xa6"           }, // L
    [ 51] = { "\x27"          , "\xa7"           }, // ; :
    [ 52] = { "\x28"          , "\xa8"           }, // ' "
    // ISO keyboards put a second key here, next to Enter, for \|. A US
    // XT scancode set has only one such key (0x2b, above); aliasing this
    // one to it is what makes an ISO board's \| key work under a
    // US-mapped guest rather than sending nothing.
    [ 50] = { "\x2b"          , "\xab"           }, // non-US-1 (\\ |)
    [ 40] = { "\x1c"          , "\x9c"           }, // Enter
    [225] = { "\x2a"          , "\xaa"           }, // LShift
    [ 29] = { "\x2c"          , "\xac"           }, // Z
    [ 27] = { "\x2d"          , "\xad"           }, // X
    [  6] = { "\x2e"          , "\xae"           }, // C
    [ 25] = { "\x2f"          , "\xaf"           }, // V
    [  5] = { "\x30"          , "\xb0"           }, // B
    [ 17] = { "\x31"          , "\xb1"           }, // N
    [ 16] = { "\x32"          , "\xb2"           }, // M
    [ 54] = { "\x33"          , "\xb3"           }, // , <
    [ 55] = { "\x34"          , "\xb4"           }, // . >
    [ 56] = { "\x35"          , "\xb5"           }, // / ?
    [229] = { "\x36"          , "\xb6"           }, // RShift
    [224] = { "\x1d"          , "\x9d"           }, // LCtrl
    [226] = { "\x38"          , "\xb8"           }, // LAlt
    [ 44] = { "\x39"          , "\xb9"           }, // space
    [230] = { "\xe0\x38"      , "\xe0\xb8"       }, // RAlt
    [228] = { "\xe0\x1d"      , "\xe0\x9d"       }, // RCtrl
    [ 73] = { "\xe0\x52"      , "\xe0\xd2"       }, // Insert
    [ 76] = { "\xe0\x53"      , "\xe0\xd3"       }, // Delete
    [ 74] = { "\xe0\x47"      , "\xe0\xc7"       }, // Home
    [ 77] = { "\xe0\x4f"      , "\xe0\xcf"       }, // End
    [ 75] = { "\xe0\x49"      , "\xe0\xc9"       }, // PgUp
    [ 78] = { "\xe0\x51"      , "\xe0\xd1"       }, // PgDn
    [ 80] = { "\xe0\x4b"      , "\xe0\xcb"       }, // Left
    [ 82] = { "\xe0\x48"      , "\xe0\xc8"       }, // Up
    [ 81] = { "\xe0\x50"      , "\xe0\xd0"       }, // Down
    [ 79] = { "\xe0\x4d"      , "\xe0\xcd"       }, // Right
    [ 83] = { "\x45"          , "\xc5"           }, // NumLock
    [ 95] = { "\x47"          , "\xc7"           }, // KP-7
    [ 92] = { "\x4b"          , "\xcb"           }, // KP-4
    [ 89] = { "\x4f"          , "\xcf"           }, // KP-1
    [ 84] = { "\xe0\x35"      , "\xe0\xb5"       }, // KP-/
    [ 96] = { "\x48"          , "\xc8"           }, // KP-8
    [ 93] = { "\x4c"          , "\xcc"           }, // KP-5
    [ 90] = { "\x50"          , "\xd0"           }, // KP-2
    [ 98] = { "\x52"          , "\xd2"           }, // KP-0
    [ 85] = { "\x37"          , "\xb7"           }, // KP-*
    [ 97] = { "\x49"          , "\xc9"           }, // KP-9
    [ 94] = { "\x4d"          , "\xcd"           }, // KP-6
    [ 91] = { "\x51"          , "\xd1"           }, // KP-3
    [ 99] = { "\x53"          , "\xd3"           }, // KP-.
    [ 86] = { "\x4a"          , "\xca"           }, // KP--
    [ 87] = { "\x4e"          , "\xce"           }, // KP-+
    [ 88] = { "\xe0\x1c"      , "\xe0\x9c"       }, // KP-Enter
    [ 41] = { "\x01"          , "\x81"           }, // Esc
    [ 58] = { "\x3b"          , "\xbb"           }, // F1
    [ 59] = { "\x3c"          , "\xbc"           }, // F2
    [ 60] = { "\x3d"          , "\xbd"           }, // F3
    [ 61] = { "\x3e"          , "\xbe"           }, // F4
    [ 62] = { "\x3f"          , "\xbf"           }, // F5
    [ 63] = { "\x40"          , "\xc0"           }, // F6
    [ 64] = { "\x41"          , "\xc1"           }, // F7
    [ 65] = { "\x42"          , "\xc2"           }, // F8
    [ 66] = { "\x43"          , "\xc3"           }, // F9
    [ 67] = { "\x44"          , "\xc4"           }, // F10
    [ 68] = { "\x57"          , "\xd7"           }, // F11
    [ 69] = { "\x58"          , "\xd8"           }, // F12
    [ 70] = { "\xe0\x37"      , "\xe0\xb7"       }, // PrtScr
    [154] = { "\x54"          , "\xd4"           }, // Alt+SysRq
    [ 71] = { "\x46"          , "\xc6"           }, // ScrollLock
    [ 72] = { "\xe1\x1d\x45\xe1\x9d\xc5", ""     }, // Pause
    [227] = { "\xe0\x5b"      , "\xe0\xdb"       }, // LWin
    [231] = { "\xe0\x5c"      , "\xe0\xdc"       }, // RWin
    // The other ISO-only key, HID usage 100 -- some 105-key boards put
    // it near Left Shift rather than next to Enter. Same reasoning as
    // usage 50 above: alias it to the one XT backslash scancode rather
    // than leave it dead.
    [100] = { "\x2b"          , "\xab"           }, // non-US-2 (\\ |)
};

#endif // USB_TO_XT_SCANCODES_H
