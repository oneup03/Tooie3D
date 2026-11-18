#include <cstdio>
#include <cstdlib>
#include <vector>

#include "ovl_patches.hpp"
#include "../../RecompiledFuncs/recomp_overlays.inl"

#include "librecomp/overlays.hpp"

void tooie::register_overlays() {
    // librecomp sorts the section table by ROM address, and the overlay
    // table holds positions in it: they stay right only if it is already in
    // that order, as N64Recomp writes it from the dump (the sections in ROM
    // order). A dump in another order would map every overlay wrong.
    for (size_t i = 1; i < ARRLEN(section_table); i++) {
        if (section_table[i].rom_addr < section_table[i - 1].rom_addr) {
            fprintf(stderr, "Tooie: the section table is not in ROM order (section %zu); "
                            "regenerate TooieSyms/dump.toml\n", i);
            std::abort();
        }
    }

    recomp::overlays::overlay_section_table_data_t sections {
        .code_sections = section_table,
        .num_code_sections = ARRLEN(section_table),
        .total_num_sections = num_sections,
    };

    recomp::overlays::overlays_by_index_t overlays {
        .table = overlay_sections_by_index,
        .len = ARRLEN(overlay_sections_by_index),
    };

    recomp::overlays::register_overlays(sections, overlays);
}

int tooie::overlay_section(uint32_t index) {
    if (index == 0 || index > ARRLEN(overlay_sections_by_index)) {
        return -1;
    }
    return overlay_sections_by_index[index - 1];
}

void tooie::load_static_sections() {
    std::vector<bool> is_overlay(ARRLEN(section_table), false);
    for (int section : overlay_sections_by_index) {
        if (section >= 0) {
            is_overlay[section] = true;
        }
    }
    for (size_t i = 0; i < ARRLEN(section_table); i++) {
        if (!is_overlay[i]) {
            const SectionTableEntry& s = section_table[i];
            load_overlays(s.rom_addr, (int32_t)s.ram_addr, s.size);
        }
    }
}
