// Execute depuis la RAM, juste apres la ROM du Pico : choisit un emplacement, le presente a l'adresse 0x10000000 et le lance.
#include "pico.h"
#include "pico/bootrom.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "hardware/structs/qmi.h"
#include "hardware/structs/scb.h"
#include "hardware/structs/nvic.h"
#include "hardware/structs/systick.h"
#include "gardien.h"
static const uint8_t *g_lit(uint32_t off) { return (const uint8_t *)XIP_BASE + off; }
static void g_efface(uint32_t off) { uint32_t s = save_and_disable_interrupts(); flash_range_erase(off, 4096); restore_interrupts(s); }
static void g_prog(uint32_t off, const uint8_t *p) { uint32_t s = save_and_disable_interrupts(); flash_range_program(off, p, 256); restore_interrupts(s); }

int main(void) {
    int k = g_choisit();
    if (k < 0) rom_reset_usb_boot(0, 0);                    // rien a lancer : le Pico apparait comme une cle USB
    watchdog_enable(16000, true);                           // le firmware a 16 s pour prendre le relais
    __asm volatile("cpsid i");
    systick_hw->csr = 0;
    for (int i = 0; i < 2; i++) { nvic_hw->icer[i] = ~0u; nvic_hw->icpr[i] = ~0u; }
    qmi_hw->atrans[0] = (G_PLACE / 4096) << 16 | G_OFF[k] / 4096;
    __dsb();
    rom_flash_flush_cache();
    const volatile uint32_t *v = (const volatile uint32_t *)XIP_BASE;
    uint32_t pile = v[0], entree = v[1];
    scb_hw->vtor = XIP_BASE;
    __asm volatile("dsb\n isb\n movs r2, #0\n msr control, r2\n isb\n msr msplim, r2\n msr msp, %0\n cpsie i\n isb\n bx %1\n" : : "r"(pile), "r"(entree) : "r2");
    __builtin_unreachable();
}
