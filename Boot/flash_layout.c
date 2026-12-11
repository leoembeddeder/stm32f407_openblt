/* STM32F407ZGT6 (1024 KB Flash, Sectors 0..11):
 * - Sectors 0..3 (0x08000000..0x0800FFFF, 64 KB): Reserved for OpenBLT Bootloader
 * - Sectors 4..11 (0x08010000..0x080FFFFF, 960 KB): Erasable/programmable User Application
 */
static const tFlashSector flashLayout[] =
{
    /* { 0x08000000, 0x04000,  0 },  flash sector  0 - 16 KB  (Bootloader) */
    /* { 0x08004000, 0x04000,  1 },  flash sector  1 - 16 KB  (Bootloader) */
    /* { 0x08008000, 0x04000,  2 },  flash sector  2 - 16 KB  (Bootloader) */
    /* { 0x0800c000, 0x04000,  3 },  flash sector  3 - 16 KB  (Bootloader) */
    { 0x08010000, 0x10000,  4 },  /* flash sector  4 - 64 KB  (User App start) */
    { 0x08020000, 0x20000,  5 },  /* flash sector  5 - 128 KB */
    { 0x08040000, 0x20000,  6 },  /* flash sector  6 - 128 KB */
    { 0x08060000, 0x20000,  7 },  /* flash sector  7 - 128 KB */
    { 0x08080000, 0x20000,  8 },  /* flash sector  8 - 128 KB */
    { 0x080A0000, 0x20000,  9 },  /* flash sector  9 - 128 KB */
    { 0x080C0000, 0x20000, 10 },  /* flash sector 10 - 128 KB */
    { 0x080E0000, 0x20000, 11 },  /* flash sector 11 - 128 KB */
};
