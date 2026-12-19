/* Identical read-only icon and emoji data for the console and both simulators. */
#ifdef __wasm__
    .section .rodata.t3dsAtlas,"",@
    .type t3dsAtlas,@object
#else
    .section .rodata
#endif
    .balign 4
    .globl t3dsAtlas
t3dsAtlas:
#ifdef T3DS_ASSETS_FROM_SIM
    .incbin "../assets/ui.bin"
#else
    .incbin "assets/ui.bin"
#endif
    .size t3dsAtlas, .-t3dsAtlas
#if defined(__linux__)
    .section .note.GNU-stack,"",%progbits
#endif
