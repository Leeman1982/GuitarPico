// presets.cpp - Zombi SS Flash Preset Storage
// Uses RP2350 flash for persistent preset storage
// Flash write operations require careful sector alignment

#include "presets.h"
#include <hardware/flash.h>
#include <hardware/sync.h>
#include <pico/critical_section.h>
#include <cstring>

PresetManager g_presets;

// Each preset needs one flash sector (4096 bytes)
// Presets start at FLASH_PRESET_OFFSET in flash
#define PRESET_SECTOR_SIZE  FLASH_SECTOR_SIZE  // 4096 bytes
#define PRESET_DATA_SIZE    sizeof(Preset)

// Flash memory is mapped starting at XIP_BASE (0x10000000)
#define FLASH_TARGET_BASE   (XIP_BASE + FLASH_PRESET_OFFSET)

uint32_t PresetManager::slotAddress(int slot) const {
    return FLASH_PRESET_OFFSET + (uint32_t)slot * PRESET_SECTOR_SIZE;
}

void PresetManager::init() {
    // Nothing special needed - flash is already initialized
}

bool PresetManager::save(int slot, const Preset& p) {
    if (slot < 0 || slot >= MAX_PRESETS) return false;

    // Prepare a sector-aligned buffer
    uint8_t sectorBuf[PRESET_SECTOR_SIZE];
    memset(sectorBuf, 0xFF, PRESET_SECTOR_SIZE);  // Flash erased = 0xFF
    memcpy(sectorBuf, &p, PRESET_DATA_SIZE);

    uint32_t addr = slotAddress(slot);

    // Flash operations must be done with interrupts disabled
    // and code running from RAM (not flash)
    uint32_t irqs = save_and_disable_interrupts();
    flash_range_erase(addr, PRESET_SECTOR_SIZE);
    flash_range_program(addr, sectorBuf, PRESET_SECTOR_SIZE);
    restore_interrupts(irqs);

    return true;
}

bool PresetManager::load(int slot, Preset& p) {
    if (slot < 0 || slot >= MAX_PRESETS) return false;

    // Read directly from flash memory-mapped region
    const uint8_t* flashData = (const uint8_t*)(FLASH_TARGET_BASE + (uint32_t)slot * PRESET_SECTOR_SIZE);
    memcpy(&p, flashData, PRESET_DATA_SIZE);

    return (p.magic == FLASH_MAGIC);
}

bool PresetManager::isValid(int slot) {
    Preset p;
    return load(slot, p);
}

void PresetManager::erase(int slot) {
    if (slot < 0 || slot >= MAX_PRESETS) return;

    uint32_t addr = slotAddress(slot);
    uint32_t irqs = save_and_disable_interrupts();
    flash_range_erase(addr, PRESET_SECTOR_SIZE);
    restore_interrupts(irqs);
}

// Last-used preset is stored in slot MAX_PRESETS (one past the user slots)
#define LAST_USED_SLOT_OFFSET  (FLASH_PRESET_OFFSET + (uint32_t)MAX_PRESETS * PRESET_SECTOR_SIZE)

void PresetManager::saveLastUsed() {
    Preset p;
    g_chain.saveToPreset(p);
    strncpy(p.name, "LAST_USED", PRESET_NAME_LEN - 1);

    uint8_t sectorBuf[PRESET_SECTOR_SIZE];
    memset(sectorBuf, 0xFF, PRESET_SECTOR_SIZE);
    memcpy(sectorBuf, &p, PRESET_DATA_SIZE);

    uint32_t irqs = save_and_disable_interrupts();
    flash_range_erase(LAST_USED_SLOT_OFFSET, PRESET_SECTOR_SIZE);
    flash_range_program(LAST_USED_SLOT_OFFSET, sectorBuf, PRESET_SECTOR_SIZE);
    restore_interrupts(irqs);
}

void PresetManager::loadLastUsed() {
    const uint8_t* flashData = (const uint8_t*)(XIP_BASE + LAST_USED_SLOT_OFFSET);
    Preset p;
    memcpy(&p, flashData, PRESET_DATA_SIZE);

    if (p.magic == FLASH_MAGIC) {
        g_chain.loadFromPreset(p);
    } else {
        g_chain.loadDefaults();
    }
}
