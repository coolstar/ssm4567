#ifndef SSM4567_STDINT_H
#define SSM4567_STDINT_H

// Use WDK fixed-width types, not the user-mode MSVC CRT headers.
typedef UINT8 uint8_t;
typedef UINT16 uint16_t;
typedef UINT32 uint32_t;

#define BIT(nr)                 (1UL << (nr))

#endif