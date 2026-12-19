/*
 * Demonworld 1 (v1.31) — Phase 2 Combat, Ranged & Magic Core Fixes
 *
 * Included from dplayx.c and invoked via apply_dw1_combat_fixes(g_ini_path).
 * Every single patch verifies exact expected bytes against dw1.exe v1.31 before writing,
 * uses VirtualProtect + FlushInstructionCache, and leaves dw1.exe untouched on disk.
 *
 * INI switches under [Fehlerbehebungen] (all default = 1):
 *   NahkampfSwapBugBeheben=1       ; [M1] 20 broken SWAP macros across 7 blocks in 0x00458B50
 *   NahkampfModifikatorenBeheben=1 ; [M2..M6] defender extra atk, facing, !=0x24||!=0x23, terrain, morale cap
 *   FernkampfBugsBeheben=1         ; [R1..R4] beschuss HP==0 & air-dmg mutation, skill uid, single-base +6
 *   MagieUndTrankBugsBeheben=1     ; [G1..G2, S1] speed potion overflow, 0x84d AP underflow, spell-fail mana
 */

static int cf_bytes_match(const uint8_t *addr, const uint8_t *expected, size_t len) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) {
        return 0;
    }
    for (size_t i = 0; i < len; ++i) {
        if (addr[i] != expected[i]) return 0;
    }
    return 1;
}

static int cf_patch_bytes(uintptr_t va, const uint8_t *expected, const uint8_t *replacement, size_t len) {
    uint8_t *addr = (uint8_t *)va;
    if (!cf_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;
    for (size_t i = 0; i < len; ++i) {
        addr[i] = replacement[i];
    }
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

static int cf_install_jmp(uintptr_t va, const uint8_t *expected, size_t len, uintptr_t target) {
    if (len < 5) return 0;
    uint8_t *addr = (uint8_t *)va;
    if (!cf_bytes_match(addr, expected, len)) return 0;

    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;

    int32_t rel = (int32_t)(target - ((uintptr_t)addr + 5));
    addr[0] = 0xE9; /* jmp rel32 */
    addr[1] = (uint8_t)(rel & 0xFF);
    addr[2] = (uint8_t)((rel >> 8) & 0xFF);
    addr[3] = (uint8_t)((rel >> 16) & 0xFF);
    addr[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (size_t i = 5; i < len; ++i) {
        addr[i] = 0x90; /* nop */
    }
    VirtualProtect(addr, len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, len);
    return 1;
}

/*
 * [R2] beschuss (0x0041DDB0) mutates [ebp+0x10] (dmg) while processing the ground unit.
 * edi is callee-saved and completely unused inside beschuss, so saving original dmg
 * into edi makes this fix 100% reentrant and thread-safe with zero global state.
 */
__attribute__((naked)) static void cf_beschuss_save_dmg_hook(void) {
    __asm__ __volatile__(
        "movl 0x10(%%ebp), %%edi\n\t"
        "movl %%eax, -0x08(%%ebp)\n\t"
        "cmpl $2, 0x14(%%ebp)\n\t"
        "pushl $0x0041DE12\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void cf_beschuss_restore_dmg_hook(void) {
    __asm__ __volatile__(
        "movl %%edi, 0x10(%%ebp)\n\t"
        "cmpl $0, 0x10(%%ebp)\n\t"
        "jge 1f\n\t"
        "pushl $0x0041DF66\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x0041DF85\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [G2] Effect 0x84d AP penalty saturating subtraction (avoids uint8_t underflow to 238..255).
 * Both hooks preserve all registers except ecx (cl receives clamped AP).
 */
__attribute__((naked)) static void cf_slow_ap_sub12_hook(void) {
    __asm__ __volatile__(
        "movzbl 0x005CD5DB(%%eax,%%eax,8), %%ecx\n\t"
        "subl $12, %%ecx\n\t"
        "jns 1f\n\t"
        "xorl %%ecx, %%ecx\n\t"
        "1:\n\t"
        "pushl $0x0046B8AF\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void cf_slow_ap_sub18_hook(void) {
    __asm__ __volatile__(
        "movzbl 0x005CD5DB(%%eax,%%eax,8), %%ecx\n\t"
        "subl $18, %%ecx\n\t"
        "jns 1f\n\t"
        "xorl %%ecx, %%ecx\n\t"
        "1:\n\t"
        "pushl $0x004A4C3E\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [S1] Spell failure mana deduction @ 0x00418745..0x00418854.
 * Replaces missing else-if chain + dead unsigned <0 check + >20 wipe hack.
 * Also reached directly from spell_backfire_hook_naked @ 0x004183F2 when KeinZauberRueckschlag=1.
 */
void __cdecl cf_apply_spell_fail_mana(int32_t caster_uid, int32_t roll) {
    if (caster_uid < 0 || caster_uid >= 500) return;

    uint8_t *mana_ptr = (uint8_t *)(0x005CD5DFu + (uint32_t)caster_uid * 45u);
    int32_t mana = (int32_t)(*mana_ptr);

    if (roll >= 20) {
        mana = 0;
    } else if (roll >= 15) {
        mana >>= 1;
    } else if (roll >= 5) {
        mana -= 5;
    } else {
        typedef int32_t (__cdecl *get_magic_cap_fn_t)(int32_t);
        int32_t cap = ((get_magic_cap_fn_t)0x00464217u)(caster_uid);
        mana -= cap;
    }

    if (mana < 0) mana = 0;
    *mana_ptr = (uint8_t)mana;
}

__attribute__((naked)) static void cf_spell_fail_mana_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl -0x128(%%ebp)\n\t"
        "pushl -0x110(%%ebp)\n\t"
        "call _cf_apply_spell_fail_mana\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "pushl $0x00418855\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [N4] reform_unit_after_melee @ 0x0045C926: contact_elem_count++ ([ebp-0x15C]) was placed
 * inside `if (contact_count[i] > max_contacts)` instead of `if (contact_count[i] > 0)`.
 * Entry: eax = sign-extended contact_count[i]; exits to 0x0045C958.
 */
__attribute__((naked)) static void cf_reform_contact_count_hook(void) {
    __asm__ __volatile__(
        "testl %%eax, %%eax\n\t"
        "jle 1f\n\t"
        "incw -0x15c(%%ebp)\n\t"
        "1:\n\t"
        "movswl -0xf0(%%ebp), %%ecx\n\t"
        "cmpl %%ecx, %%eax\n\t"
        "jle 2f\n\t"
        "movw %%ax, -0xf0(%%ebp)\n\t"
        "movw -0x10(%%ebp), %%ax\n\t"
        "movw %%ax, -0x0c(%%ebp)\n\t"
        "2:\n\t"
        "pushl $0x0045C958\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [RB4b] overwatch_ranged_volley @ 0x00461ACB: when prior_count[i] != 0 (supporter bundled
 * into an earlier shooter's roll), clear att_elems[i] = 0 before skipping to 0x00461B90 so
 * bundled supporters never turn into guaranteed 1-HP auto-hits in the execution loop.
 */
__attribute__((naked)) static void cf_ranged_supporter_clear_hook(void) {
    __asm__ __volatile__(
        "testl %%eax, %%eax\n\t"
        "jne 1f\n\t"
        "pushl $0x00461AD3\n\t"
        "ret\n\t"
        "1:\n\t"
        "movswl -0xf8(%%ebp), %%eax\n\t"
        "movw $0, -0xf4(%%ebp,%%eax,2)\n\t"
        "pushl $0x00461B90\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [SM8] replace_item @ 0x0046BA18 (cdecl): original lacked break/return so using one potion
 * consumed all duplicate copies in D[uid].items[0..4]. Keep replace-all only for turn resets.
 */
static int32_t __cdecl cf_hook_replace_item(int32_t uid, int32_t old_id, int32_t new_id) {
    if (uid < 0 || uid >= 500) return 0;
    uint8_t *items = (uint8_t *)(0x005CD5E4u + (uint32_t)uid * 45u);
    int replace_all = (old_id == 0x97 || old_id == 0x13 || old_id == 0x15);
    for (int i = 0; i < 5; ++i) {
        if ((int32_t)items[i] == old_id) {
            items[i] = (uint8_t)new_id;
            if (!replace_all) break;
        }
    }
    return 0;
}

/*
 * [SM9] Healing potion (0x35) @ 0x0046ADF0..0x0046AE4C: original copied min(elem[0].hp+2, max_hp)
 * onto all elements, which could hurt healthy rear elements. Heal each living element individually.
 */
void __cdecl cf_heal_potion_unit(int32_t uid) {
    if (uid < 0 || uid >= 500) return;
    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
    int32_t count  = (int32_t)u[0x06];
    int32_t max_hp = (int32_t)u[0x1D];
    const uint16_t *elem_ids = (const uint16_t *)(u + 0x4D);
    if (count > 20) count = 20;
    for (int i = 0; i < count; ++i) {
        uint32_t eid = (uint32_t)elem_ids[i];
        int16_t *hp_ptr = (int16_t *)(0x0054BD0Fu + eid * 65u);
        int32_t hp = (int32_t)(*hp_ptr);
        if (hp >= 0) {
            hp += 2;
            if (hp > max_hp) hp = max_hp;
            *hp_ptr = (int16_t)hp;
        }
    }
}

__attribute__((naked)) static void cf_heal_potion_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _cf_heal_potion_unit\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0046AE4C\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [SL1] load_gam @ 0x0044C2CA: hazard_map (0x56C61C) and fog_map (0x5EF860) were never
 * freed/reallocated/zeroed on map-size change (heap buffer overflow on larger maps).
 */
uint32_t __cdecl cf_sl1_reallocate_maps(void) {
    HANDLE hHeap = *(HANDLE *)0x004F9D04u;
    uint32_t tiles = *(uint32_t *)0x005CF91Cu;
    if (hHeap && tiles > 0u && tiles < 0x1000000u) {
        void **p_hazard = (void **)0x0056C61Cu;
        void **p_fog    = (void **)0x005EF860u;
        if (*p_hazard) HeapFree(hHeap, 0, *p_hazard);
        *p_hazard = HeapAlloc(hHeap, HEAP_ZERO_MEMORY, tiles);
        if (*p_fog) HeapFree(hHeap, 0, *p_fog);
        *p_fog = HeapAlloc(hHeap, HEAP_ZERO_MEMORY, tiles);
    }
    return tiles;
}

__attribute__((naked)) static void cf_sl1_maps_hook(void) {
    __asm__ __volatile__(
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "call _cf_sl1_reallocate_maps\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "pushl $0x0044C2CF\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [SL2] update_highscore_file @ 0x00401B8B: check both read handle [ebp-0x414] and
 * write handle [ebp-0x410] for NULL before entering fputs loop.
 */
__attribute__((naked)) static void cf_sl2_hit_nullcheck_hook(void) {
    __asm__ __volatile__(
        "cmpl $0, -0x414(%%ebp)\n\t"
        "je 1f\n\t"
        "cmpl $0, -0x410(%%ebp)\n\t"
        "je 1f\n\t"
        "pushl $0x00401B98\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x00401CEE\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [AI3] get_next_geg @ 0x00407839 & 0x00407879: loaded [ebp-0x48] (target_uid) instead of
 * self_uid (int16_t [ebp+0x08]) when reading unit BP for pursuit/focus radius checks.
 */
__attribute__((naked)) static void cf_ai3_self_bp_hook1(void) {
    __asm__ __volatile__(
        "movswl 0x08(%%ebp), %%eax\n\t"
        "movl %%eax, %%ecx\n\t"
        "pushl $0x0040783E\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void cf_ai3_self_bp_hook2(void) {
    __asm__ __volatile__(
        "movswl 0x08(%%ebp), %%eax\n\t"
        "movl %%eax, %%edx\n\t"
        "pushl $0x0040787E\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

static void apply_dw1_combat_fixes(const char *ini_path) {
    /*
     * [M1] Broken SWAP macro in core melee resolver (0x00458B50): 20 no-op swaps in 7 blocks.
     * Fixes:
     *   - 7x att <-> def:           mov [ebp+0x8], eax  -> mov [ebp+0xC], eax
     *   - 7x att_prio <-> def_prio: mov [ebp-0x98], ax  -> mov [ebp-0xA4], ax
     *   - 6x def_loss <-> att_loss: replace 33B with xchg-based swap (15B + 18 NOPs)
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "NahkampfSwapBugBeheben", 1, ini_path) != 0) {
        static const uint8_t att_swap_exp[3] = { 0x89, 0x45, 0x08 };
        static const uint8_t att_swap_rep[3] = { 0x89, 0x45, 0x0C };
        static const uintptr_t att_swap_addrs[7] = {
            0x004596A5u, 0x0045A85Eu, 0x0045A8EAu, 0x0045A96Au,
            0x0045A9E7u, 0x0045AC3Cu, 0x0045ACD1u
        };
        for (int i = 0; i < 7; ++i) {
            cf_patch_bytes(att_swap_addrs[i], att_swap_exp, att_swap_rep, sizeof(att_swap_exp));
        }

        static const uint8_t prio_swap_exp[7] = { 0x66, 0x89, 0x85, 0x68, 0xFF, 0xFF, 0xFF };
        static const uint8_t prio_swap_rep[7] = { 0x66, 0x89, 0x85, 0x5C, 0xFF, 0xFF, 0xFF };
        static const uintptr_t prio_swap_addrs[7] = {
            0x004596CBu, 0x0045A884u, 0x0045A910u, 0x0045A990u,
            0x0045AA0Du, 0x0045AC62u, 0x0045ACF7u
        };
        for (int i = 0; i < 7; ++i) {
            cf_patch_bytes(prio_swap_addrs[i], prio_swap_exp, prio_swap_rep, sizeof(prio_swap_exp));
        }

        static const uint8_t loss_swap_exp[33] = {
            0x66, 0x8B, 0x45, 0x80,                         /* mov ax, [ebp-0x80] */
            0x66, 0x89, 0x85, 0x6C, 0xFF, 0xFF, 0xFF,       /* mov [ebp-0x94], ax */
            0x66, 0x8B, 0x85, 0x78, 0xFF, 0xFF, 0xFF,       /* mov ax, [ebp-0x88] */
            0x66, 0x89, 0x45, 0x80,                         /* mov [ebp-0x80], ax */
            0x66, 0x8B, 0x85, 0x6C, 0xFF, 0xFF, 0xFF,       /* mov ax, [ebp-0x94] */
            0x66, 0x89, 0x45, 0x80                          /* mov [ebp-0x80], ax (BUG!) */
        };
        static const uint8_t loss_swap_rep[33] = {
            0x66, 0x8B, 0x45, 0x80,                         /* mov  ax, [ebp-0x80] */
            0x66, 0x87, 0x85, 0x78, 0xFF, 0xFF, 0xFF,       /* xchg ax, [ebp-0x88] */
            0x66, 0x89, 0x45, 0x80,                         /* mov  [ebp-0x80], ax */
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90
        };
        static const uintptr_t loss_swap_addrs[6] = {
            0x0045A826u, 0x0045A8B2u, 0x0045A932u,
            0x0045A9AFu, 0x0045AC04u, 0x0045AC99u
        };
        for (int i = 0; i < 6; ++i) {
            cf_patch_bytes(loss_swap_addrs[i], loss_swap_exp, loss_swap_rep, sizeof(loss_swap_exp));
        }
    }

    /*
     * [M2..M6] Melee modifier & morale fixes:
     *   [M2] 0x0045A38D: defender extra counterattack cmp eax, 2 -> cmp eax, 1
     *   [M3] 0x0045BCED: defender facing lock checks [ebp-0x40] (att) -> [ebp-0x48] (def)
     *   [M4] 0x0045BE82: impossible !=0x24 || !=0x23 jne 0x45BE99 -> je 0x45BEA1
     *   [M5] 0x0045BF71: duplicate att_terrain [ebp-0x44] -> def_terrain [ebp-0x4C]
     *   [M6] 0x00463414: morale commander bounds jg -> jge
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "NahkampfModifikatorenBeheben", 1, ini_path) != 0) {
        /* [M2] */
        static const uint8_t m2_exp[10] = { 0x0F, 0xBF, 0x85, 0x60, 0xFF, 0xFF, 0xFF, 0x83, 0xF8, 0x02 };
        static const uint8_t m2_rep[10] = { 0x0F, 0xBF, 0x85, 0x60, 0xFF, 0xFF, 0xFF, 0x83, 0xF8, 0x01 };
        cf_patch_bytes(0x0045A386u, m2_exp, m2_rep, sizeof(m2_exp));

        /* [M3] */
        static const uint8_t m3_exp[3] = { 0x8B, 0x45, 0xC0 };
        static const uint8_t m3_rep[3] = { 0x8B, 0x45, 0xB8 };
        cf_patch_bytes(0x0045BCEDu, m3_exp, m3_rep, sizeof(m3_exp));

        /* [M4] */
        static const uint8_t m4_exp[6] = { 0x0F, 0x85, 0x11, 0x00, 0x00, 0x00 };
        static const uint8_t m4_rep[6] = { 0x0F, 0x84, 0x19, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x0045BE82u, m4_exp, m4_rep, sizeof(m4_exp));

        /* [M5] */
        static const uint8_t m5_exp[30] = {
            0x83, 0x7D, 0xBC, 0x07, 0x0F, 0x84, 0x14, 0x00, 0x00, 0x00,
            0x83, 0x7D, 0xBC, 0x11, 0x0F, 0x84, 0x0A, 0x00, 0x00, 0x00,
            0x83, 0x7D, 0xBC, 0x12, 0x0F, 0x85, 0x08, 0x00, 0x00, 0x00
        };
        static const uint8_t m5_rep[30] = {
            0x83, 0x7D, 0xB4, 0x07, 0x0F, 0x84, 0x14, 0x00, 0x00, 0x00,
            0x83, 0x7D, 0xB4, 0x11, 0x0F, 0x84, 0x0A, 0x00, 0x00, 0x00,
            0x83, 0x7D, 0xB4, 0x12, 0x0F, 0x85, 0x08, 0x00, 0x00, 0x00
        };
        cf_patch_bytes(0x0045BF71u, m5_exp, m5_rep, sizeof(m5_exp));

        /* [M6] */
        static const uint8_t m6_exp[6] = { 0x0F, 0x8F, 0x78, 0x00, 0x00, 0x00 };
        static const uint8_t m6_rep[6] = { 0x0F, 0x8D, 0x78, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x00463414u, m6_exp, m6_rep, sizeof(m6_exp));

        /* [N1] 0x0045BAE2: (0+6-5-2)%6 == -1 loses +2 flank bonus -> add ecx, 12 */
        static const uint8_t n1_exp[3] = { 0x83, 0xC1, 0x06 };
        static const uint8_t n1_rep[3] = { 0x83, 0xC1, 0x0C };
        cf_patch_bytes(0x0045BAE2u, n1_exp, n1_rep, sizeof(n1_exp));

        /* [N2] 0x0045C19B: validate_unit_elems checks DynamicUnit[i] -> DynamicUnit[uid] */
        static const uint8_t n2_exp[4] = { 0x0F, 0xBF, 0x45, 0xB4 };
        static const uint8_t n2_rep[4] = { 0x8B, 0x45, 0x08, 0x90 };
        cf_patch_bytes(0x0045C19Bu, n2_exp, n2_rep, sizeof(n2_exp));

        /* [N4] 0x0045C926: reform_unit_after_melee counts contact_elem_count for all contact > 0 */
        static const uint8_t n4_exp[7] = { 0x0F, 0xBF, 0x8D, 0x10, 0xFF, 0xFF, 0xFF };
        cf_install_jmp(0x0045C926u, n4_exp, sizeof(n4_exp), (uintptr_t)&cf_reform_contact_count_hook);

        /* [N7] 0x0045B751: auto-followup round jmp 0x458CE8 -> 0x458B5C (re-init locals/dead_count) */
        static const uint8_t n7_exp[5] = { 0xE9, 0x92, 0xD5, 0xFF, 0xFF };
        static const uint8_t n7_rep[5] = { 0xE9, 0x06, 0xD4, 0xFF, 0xFF };
        cf_patch_bytes(0x0045B751u, n7_exp, n7_rep, sizeof(n7_exp));
    }

    /*
     * [R1..R4] Ranged & artillery fixes:
     *   [R1] 0x0041DF09 & 0x0041DFC9: beschuss HP==0 off-by-one jg -> jge (ground & air)
     *   [R2] 0x0041DE0B & 0x0041DF5C: preserve original [ebp+0x10] dmg across ground layer
     *   [R3] 0x00463E46: get_combat_skill(uid, 2) reads global 0x5CF904 -> [ebp+0x8]
     *   [R4] 0x00462D14: single-element unit (U+0x05 == 1) rear=0, flank=0 (fixes +6 bug)
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "FernkampfBugsBeheben", 1, ini_path) != 0) {
        /* [R1] */
        static const uint8_t r1_exp[6] = { 0x0F, 0x8F, 0x15, 0x00, 0x00, 0x00 };
        static const uint8_t r1_rep[6] = { 0x0F, 0x8D, 0x15, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x0041DF09u, r1_exp, r1_rep, sizeof(r1_exp));
        cf_patch_bytes(0x0041DFC9u, r1_exp, r1_rep, sizeof(r1_exp));

        /* [R2] */
        static const uint8_t r2a_exp[7] = { 0x89, 0x45, 0xF8, 0x83, 0x7D, 0x14, 0x02 };
        static const uint8_t r2b_exp[10] = {
            0x83, 0x7D, 0x10, 0x00,
            0x0F, 0x8D, 0x1F, 0x00, 0x00, 0x00
        };
        if (cf_bytes_match((const uint8_t *)0x0041DE0Bu, r2a_exp, sizeof(r2a_exp)) &&
            cf_bytes_match((const uint8_t *)0x0041DF5Cu, r2b_exp, sizeof(r2b_exp))) {
            cf_install_jmp(0x0041DE0Bu, r2a_exp, sizeof(r2a_exp), (uintptr_t)&cf_beschuss_save_dmg_hook);
            cf_install_jmp(0x0041DF5Cu, r2b_exp, sizeof(r2b_exp), (uintptr_t)&cf_beschuss_restore_dmg_hook);
        }

        /* [R3] */
        static const uint8_t r3_exp[5] = { 0xA1, 0x04, 0xF9, 0x5C, 0x00 };
        static const uint8_t r3_rep[5] = { 0x8B, 0x45, 0x08, 0x90, 0x90 };
        cf_patch_bytes(0x00463E46u, r3_exp, r3_rep, sizeof(r3_exp));

        /* [R4] */
        static const uint8_t r4_exp[6] = { 0x66, 0xC7, 0x45, 0xEC, 0x01, 0x00 };
        static const uint8_t r4_rep[6] = { 0x66, 0xC7, 0x45, 0xEC, 0x00, 0x00 };
        cf_patch_bytes(0x00462D14u, r4_exp, r4_rep, sizeof(r4_exp));

        /* [RB1] 0x00467122: cannon splash pushes (y, x) instead of (ny, nx) -> 7x center hit! */
        static const uint8_t rb1_exp[8] = { 0x8B, 0x45, 0x0C, 0x50, 0x8B, 0x45, 0x08, 0x50 };
        static const uint8_t rb1_rep[8] = { 0x8B, 0x45, 0xFC, 0x50, 0x8B, 0x45, 0xDC, 0x50 };
        cf_patch_bytes(0x00467122u, rb1_exp, rb1_rep, sizeof(rb1_exp));

        /* [RB2] 0x00466B78 (mortar) & 0x00467120 (cannon): double -1 in splash (-2 -> -1) */
        static const uint8_t rb2a_exp[3] = { 0x03, 0xC8, 0x49 }; /* add ecx, eax; dec ecx */
        static const uint8_t rb2a_rep[3] = { 0x03, 0xC8, 0x90 }; /* add ecx, eax; nop */
        cf_patch_bytes(0x00466B76u, rb2a_exp, rb2a_rep, sizeof(rb2a_exp));

        static const uint8_t rb2b_exp[4] = { 0x8B, 0x45, 0xEC, 0x48 }; /* mov eax, [ebp-0x14]; dec eax */
        static const uint8_t rb2b_rep[4] = { 0x8B, 0x45, 0xEC, 0x90 }; /* mov eax, [ebp-0x14]; nop */
        cf_patch_bytes(0x0046711Du, rb2b_exp, rb2b_rep, sizeof(rb2b_exp));

        /* [RB4b] 0x00461ACB: clear att_elems[i] for bundled volley supporters before skipping */
        static const uint8_t rb4b_exp[8] = { 0x85, 0xC0, 0x0F, 0x85, 0xBD, 0x00, 0x00, 0x00 };
        cf_install_jmp(0x00461ACBu, rb4b_exp, sizeof(rb4b_exp), (uintptr_t)&cf_ranged_supporter_clear_hook);

        /* [RB5] 0x00462C6B: ranged flank modulo (0+6-5-2)%6 == -1 -> add edx, 12 */
        static const uint8_t rb5_exp[3] = { 0x83, 0xC2, 0x06 };
        static const uint8_t rb5_rep[3] = { 0x83, 0xC2, 0x0C };
        cf_patch_bytes(0x00462C6Bu, rb5_exp, rb5_rep, sizeof(rb5_exp));

        /* [RB9] 0x004B0E92: forest LOS budget==0 jumped to return 1 (clear) -> return 0 (blocked) */
        static const uint8_t rb9_exp[5] = { 0xE9, 0x14, 0x00, 0x00, 0x00 };
        static const uint8_t rb9_rep[5] = { 0x31, 0xC0, 0xEB, 0x1F, 0x90 }; /* xor eax,eax; jmp +0x1f (0x4b0eb5); nop */
        cf_patch_bytes(0x004B0E92u, rb9_exp, rb9_rep, sizeof(rb9_exp));
    }

    /*
     * [G1, G2, S1] Magic & potion fixes:
     *   [G1] 0x0046AF76..0x0046AFA1 (43B): speed potion ap = max(ap, 48) instead of (uint8_t)(ap + bp*48)
     *   [G2] 0x0046B8A5 (-12) & 0x004A4C34 (-18): effect 0x84d AP saturating subtraction (>= 0)
     *   [S1] 0x00418745: clean else-if spell-failure mana deduction with >= 0 clamp
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "MagieUndTrankBugsBeheben", 1, ini_path) != 0) {
        /* [G1] */
        static const uint8_t g1_exp[43] = {
            0x8A, 0x8C, 0xC0, 0x3F, 0xC6, 0x56, 0x00,       /* mov cl, [eax+eax*8+0x56c63f] */
            0xC1, 0xE1, 0x04,                               /* shl ecx, 4 */
            0x8D, 0x04, 0x49,                               /* lea eax, [ecx+ecx*2] (bp*48!) */
            0x8B, 0x4D, 0x08,                               /* mov ecx, [ebp+0x8] */
            0x8D, 0x0C, 0x89,                               /* lea ecx, [ecx+ecx*4] */
            0x33, 0xD2,                                     /* xor edx, edx */
            0x8A, 0x94, 0xC9, 0xDB, 0xD5, 0x5C, 0x00,       /* mov dl, [ecx+ecx*8+0x5cd5db] */
            0x03, 0xC2,                                     /* add eax, edx */
            0x8B, 0x4D, 0x08,                               /* mov ecx, [ebp+0x8] */
            0x8D, 0x0C, 0x89,                               /* lea ecx, [ecx+ecx*4] */
            0x88, 0x84, 0xC9, 0xDB, 0xD5, 0x5C, 0x00        /* mov [ecx+ecx*8+0x5cd5db], al */
        };
        static const uint8_t g1_rep[43] = {
            0x8B, 0x4D, 0x08,                               /* mov ecx, [ebp+0x8] */
            0x8D, 0x0C, 0x89,                               /* lea ecx, [ecx+ecx*4] */
            0x80, 0xBC, 0xC9, 0xDB, 0xD5, 0x5C, 0x00, 0x30, /* cmp byte ptr [ecx+ecx*8+0x5cd5db], 0x30 */
            0x73, 0x08,                                     /* jae +8 (skip) */
            0xC6, 0x84, 0xC9, 0xDB, 0xD5, 0x5C, 0x00, 0x30, /* mov byte ptr [ecx+ecx*8+0x5cd5db], 0x30 */
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
            0x90, 0x90, 0x90, 0x90, 0x90
        };
        cf_patch_bytes(0x0046AF76u, g1_exp, g1_rep, sizeof(g1_exp));

        /* [G2a] 0x0046B8A5 (-12) */
        static const uint8_t g2a_exp[10] = {
            0x8A, 0x8C, 0xC0, 0xDB, 0xD5, 0x5C, 0x00,
            0x83, 0xE9, 0x0C
        };
        cf_install_jmp(0x0046B8A5u, g2a_exp, sizeof(g2a_exp), (uintptr_t)&cf_slow_ap_sub12_hook);

        /* [G2b] 0x004A4C34 (-18) */
        static const uint8_t g2b_exp[10] = {
            0x8A, 0x8C, 0xC0, 0xDB, 0xD5, 0x5C, 0x00,
            0x83, 0xE9, 0x12
        };
        cf_install_jmp(0x004A4C34u, g2b_exp, sizeof(g2b_exp), (uintptr_t)&cf_slow_ap_sub18_hook);

        /* [S1] 0x00418745 */
        static const uint8_t s1_exp[7] = {
            0x83, 0xBD, 0xD8, 0xFE, 0xFF, 0xFF, 0x14        /* cmp dword ptr [ebp-0x128], 20 */
        };
        cf_install_jmp(0x00418745u, s1_exp, sizeof(s1_exp), (uintptr_t)&cf_spell_fail_mana_hook);

        /* [SM2] 0x0041C12A: Wahnsinn (0x88D) rand() % 7 -> % 6 (fixes OOB hex direction 6) */
        static const uint8_t sm2_exp[5] = { 0xB9, 0x07, 0x00, 0x00, 0x00 };
        static const uint8_t sm2_rep[5] = { 0xB9, 0x06, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x0041C12Au, sm2_exp, sm2_rep, sizeof(sm2_exp));

        /* [SM8] 0x0046BA18: replace_item stops after first match (except turn-reset IDs) */
        static const uint8_t sm8_exp[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04, 0x53, 0x56, 0x57 };
        cf_install_jmp(0x0046BA18u, sm8_exp, sizeof(sm8_exp), (uintptr_t)&cf_hook_replace_item);

        /* [SM9] 0x0046ADF0: Healing potion (0x35) heals each element individually */
        static const uint8_t sm9_exp[7] = { 0xC7, 0x45, 0xFC, 0x00, 0x00, 0x00, 0x00 };
        cf_install_jmp(0x0046ADF0u, sm9_exp, sizeof(sm9_exp), (uintptr_t)&cf_heal_potion_hook);

        /* [SM11] 0x00419CA1: Kleine Freunde (0x862) ORs 0x4F9764 instead of overwriting weather flags */
        static const uint8_t sm11_exp[10] = { 0xC7, 0x05, 0x64, 0x97, 0x4F, 0x00, 0x00, 0x00, 0x00, 0x02 };
        static const uint8_t sm11_rep[10] = { 0x81, 0x0D, 0x64, 0x97, 0x4F, 0x00, 0x00, 0x00, 0x00, 0x02 };
        cf_patch_bytes(0x00419CA1u, sm11_exp, sm11_rep, sizeof(sm11_exp));

        /* [SM15] 0x00418E35: MP wait flag 0x4F9F1C cleared (and ~8) instead of ORed (or 8) */
        static const uint8_t sm15_exp[7] = { 0x83, 0x0D, 0x1C, 0x9F, 0x4F, 0x00, 0x08 };
        static const uint8_t sm15_rep[7] = { 0x83, 0x25, 0x1C, 0x9F, 0x4F, 0x00, 0xF7 };
        cf_patch_bytes(0x00418E35u, sm15_exp, sm15_rep, sizeof(sm15_exp));
    }

    /*
     * [MT1, MT2, MT4, MT5, MT7, MT9] Phase 3 Morale, Formation & Terrain fixes:
     *   [MT1] 0x0046369D: discipline_check commander bounds jg -> jge
     *   [MT2] 0x00408273 & 0x0040872C: rout_unit MP packet 0x1F sends 0x5F8798 instead of 0x5F7D40
     *   [MT4] 0x004A77E3: change_formation only writes D[uid]+0x0B when active_form == 2 (Karree)
     *   [MT5] 0x0049FA4F: calc_step_move_cost reads arg uid [ebp+0x10] instead of global 0x5EF724
     *   [MT7] 0x004A51BD: check_hex_hazard_damage passes elem_id [ebp-0x04] instead of 0x88F
     *   [MT9] 0x004F833C: Karree tier 3 slot [14] duplicate (1,2) -> (2,1)
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "MoralFormationGelaendeBeheben", 1, ini_path) != 0) {
        /* [MT1] */
        static const uint8_t mt1_exp[6] = { 0x0F, 0x8F, 0x77, 0x00, 0x00, 0x00 };
        static const uint8_t mt1_rep[6] = { 0x0F, 0x8D, 0x77, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x0046369Du, mt1_exp, mt1_rep, sizeof(mt1_exp));

        /* [MT2] */
        static const uint8_t mt2_exp[5] = { 0x68, 0x40, 0x7D, 0x5F, 0x00 };
        static const uint8_t mt2_rep[5] = { 0x68, 0x98, 0x87, 0x5F, 0x00 };
        cf_patch_bytes(0x00408273u, mt2_exp, mt2_rep, sizeof(mt2_exp));
        cf_patch_bytes(0x0040872Cu, mt2_exp, mt2_rep, sizeof(mt2_exp));

        /* [MT4] test ecx,ecx; je +0x10 -> cmp ecx,2; jne +0x13 (0x4A77FB); nop x3 */
        static const uint8_t mt4_exp[8] = { 0x85, 0xC9, 0x0F, 0x84, 0x10, 0x00, 0x00, 0x00 };
        static const uint8_t mt4_rep[8] = { 0x83, 0xF9, 0x02, 0x75, 0x13, 0x90, 0x90, 0x90 };
        cf_patch_bytes(0x004A77E3u, mt4_exp, mt4_rep, sizeof(mt4_exp));

        /* [MT5] */
        static const uint8_t mt5_exp[5] = { 0xA1, 0x24, 0xF7, 0x5E, 0x00 };
        static const uint8_t mt5_rep[5] = { 0x8B, 0x45, 0x10, 0x90, 0x90 };
        cf_patch_bytes(0x0049FA4Fu, mt5_exp, mt5_rep, sizeof(mt5_exp));

        /* [MT7] */
        static const uint8_t mt7_exp[5] = { 0x68, 0x8F, 0x08, 0x00, 0x00 };
        static const uint8_t mt7_rep[5] = { 0xFF, 0x75, 0xFC, 0x90, 0x90 };
        cf_patch_bytes(0x004A51BDu, mt7_exp, mt7_rep, sizeof(mt7_exp));

        /* [MT9] */
        static const uint8_t mt9_exp[6] = { 0x01, 0x00, 0x02, 0x00, 0x02, 0x00 };
        static const uint8_t mt9_rep[6] = { 0x02, 0x00, 0x01, 0x00, 0x02, 0x00 };
        cf_patch_bytes(0x004F833Cu, mt9_exp, mt9_rep, sizeof(mt9_exp));
    }

    /*
     * [SL1, SL2] Phase 4 Save/Load stability fixes:
     *   [SL1] 0x0044C2CA: reallocate & zero hazard_map (0x56C61C) + fog_map (0x5EF860) on map load
     *   [SL2] 0x00401B8B: check both read [ebp-0x414] & write [ebp-0x410] handles for hi.t
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "SaveLoadBugsBeheben", 1, ini_path) != 0) {
        static const uint8_t sl1_exp[5] = { 0xA1, 0x1C, 0xF9, 0x5C, 0x00 };
        cf_install_jmp(0x0044C2CAu, sl1_exp, sizeof(sl1_exp), (uintptr_t)&cf_sl1_maps_hook);

        static const uint8_t sl2_exp[13] = {
            0x83, 0xBD, 0xEC, 0xFB, 0xFF, 0xFF, 0x00,
            0x0F, 0x84, 0x56, 0x01, 0x00, 0x00
        };
        cf_install_jmp(0x00401B8Bu, sl2_exp, sizeof(sl2_exp), (uintptr_t)&cf_sl2_hit_nullcheck_hook);
    }

    /*
     * [AI3, AI7, AI8] Chapter 05 AI & Pathfinding bugfixes:
     *   [AI3] 0x00407839 & 0x00407879: get_next_geg reads self_uid BP instead of target_uid BP
     *   [AI7] 0x00405794, 0x00405827, 0x00405993: DO_C_UNIT/DO_UNIT_NEW check elem_count (+0x06) instead of race (+0x02)
     *   [AI8] 0x004142E2: check_hex_ring_around_unit parity check test eax,eax -> test al,1
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "KIBugsBeheben", 1, ini_path) != 0) {
        /* [AI3] */
        static const uint8_t ai3a_exp[5] = { 0x8B, 0x45, 0xB8, 0x8B, 0xC8 }; /* mov eax,[ebp-0x48]; mov ecx,eax */
        static const uint8_t ai3b_exp[5] = { 0x8B, 0x45, 0xB8, 0x8B, 0xD0 }; /* mov eax,[ebp-0x48]; mov edx,eax */
        cf_install_jmp(0x00407839u, ai3a_exp, sizeof(ai3a_exp), (uintptr_t)&cf_ai3_self_bp_hook1);
        cf_install_jmp(0x00407879u, ai3b_exp, sizeof(ai3b_exp), (uintptr_t)&cf_ai3_self_bp_hook2);

        /* [AI7] */
        static const uint8_t ai7_exp[7] = { 0x8A, 0x8C, 0xC0, 0x2A, 0xC6, 0x56, 0x00 };
        static const uint8_t ai7_rep[7] = { 0x8A, 0x8C, 0xC0, 0x2E, 0xC6, 0x56, 0x00 };
        cf_patch_bytes(0x00405794u, ai7_exp, ai7_rep, sizeof(ai7_exp));
        cf_patch_bytes(0x00405827u, ai7_exp, ai7_rep, sizeof(ai7_exp));
        cf_patch_bytes(0x00405993u, ai7_exp, ai7_rep, sizeof(ai7_exp));

        /* [AI8] */
        static const uint8_t ai8_exp[8] = { 0x85, 0xC0, 0x0F, 0x84, 0x0C, 0x00, 0x00, 0x00 };
        static const uint8_t ai8_rep[8] = { 0xA8, 0x01, 0x0F, 0x84, 0x0C, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x004142E2u, ai8_exp, ai8_rep, sizeof(ai8_exp));
    }

    /*
     * [UI1, UI2, UI3, UI5, UI9] Chapter 06 DirectDraw 16-bit Renderer & Sprite Cache fixes:
     *   [UI1] 0x004930C4: single-surface fallback shl [0x5023F4],1 -> sar [0x5023F4],1
     *   [UI2] 0x004C8F99 & 0x004C8F9F: dd_lock_offscreen Restore() on Offscreen (0x60636C) instead of Primary (0x606D74)
     *   [UI3] 0x0049AF0B & 0x0049AF4D: RGB565 LSB mask 0x0861 -> 0x0821 (fixes green-tint/banding in 16-bit alpha)
     *   [UI5] 0x004C132B: alpha_blit RGB555 palette copy off-by-one jge -> jg
     *   [UI9] 0x0047DD95: 30,000-slot sprite cache off-by-one jg -> jge
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "GrafikRendererBugsBeheben", 1, ini_path) != 0) {
        /* [UI1] */
        static const uint8_t ui1_exp[6] = { 0xD1, 0x25, 0xF4, 0x23, 0x50, 0x00 };
        static const uint8_t ui1_rep[6] = { 0xD1, 0x3D, 0xF4, 0x23, 0x50, 0x00 };
        cf_patch_bytes(0x004930C4u, ui1_exp, ui1_rep, sizeof(ui1_exp));

        /* [UI2] */
        static const uint8_t ui2_exp[11] = {
            0xA1, 0x74, 0x6D, 0x60, 0x00, 0x50,
            0xA1, 0x74, 0x6D, 0x60, 0x00
        };
        static const uint8_t ui2_rep[11] = {
            0xA1, 0x6C, 0x63, 0x60, 0x00, 0x50,
            0xA1, 0x6C, 0x63, 0x60, 0x00
        };
        cf_patch_bytes(0x004C8F99u, ui2_exp, ui2_rep, sizeof(ui2_exp));

        /* [UI3] */
        static const uint8_t ui3_exp[7] = { 0xC7, 0x45, 0xFC, 0x61, 0x08, 0x00, 0x00 };
        static const uint8_t ui3_rep[7] = { 0xC7, 0x45, 0xFC, 0x21, 0x08, 0x00, 0x00 };
        cf_patch_bytes(0x0049AF0Bu, ui3_exp, ui3_rep, sizeof(ui3_exp));
        cf_patch_bytes(0x0049AF4Du, ui3_exp, ui3_rep, sizeof(ui3_exp));

        /* [UI5] */
        static const uint8_t ui5_exp[3] = { 0x49, 0x7D, 0xF1 };
        static const uint8_t ui5_rep[3] = { 0x49, 0x7F, 0xF1 };
        cf_patch_bytes(0x004C132Bu, ui5_exp, ui5_rep, sizeof(ui5_exp));

        /* [UI9] */
        static const uint8_t ui9_exp[6] = { 0x0F, 0x8F, 0x6F, 0x00, 0x00, 0x00 };
        static const uint8_t ui9_rep[6] = { 0x0F, 0x8D, 0x6F, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x0047DD95u, ui9_exp, ui9_rep, sizeof(ui9_exp));
    }

    /*
     * [SC1, SC2, SC9, SC10, SC11, SC12, SC13] Chapter 07 Scenario Script & Victory/Defeat fixes:
     *   [SC1]  0x004B232C: Op 0x28 sets found_uid = i ([ebp-0x14]) instead of hardcoded 1
     *   [SC2]  0x004B26AA: Op 0x2C inverted strcmp je -> jne
     *   [SC9]  0x004B6E83: duplicate 0x816 check -> 0x817
     *   [SC10] 0x004B88D8/F0/90B: Win 0x80 reads 0x4F9830 instead of 0x4F982C (3x)
     *   [SC11] 0x004B8A4B/63/7E:  Lose 0x80 reads 0x4F98B8 instead of 0x4F98B4 (3x)
     *   [SC12] 0x004B8D80/94/AC/C7/E2: Win 0x200 reads 0x4F9838 instead of 0x4F9828 (5x)
     *   [SC13] 0x004B8F60/74/8C/A7/C2: Lose 0x200 reads 0x4F98C0 instead of 0x4F98B0 (5x)
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "SzenarioScriptBugsBeheben", 1, ini_path) != 0) {
        /* [SC1] */
        static const uint8_t sc1_exp[7] = { 0xC7, 0x45, 0xF8, 0x01, 0x00, 0x00, 0x00 };
        static const uint8_t sc1_rep[7] = { 0x8B, 0x45, 0xEC, 0x89, 0x45, 0xF8, 0x90 };
        cf_patch_bytes(0x004B232Cu, sc1_exp, sc1_rep, sizeof(sc1_exp));

        /* [SC2] */
        static const uint8_t sc2_exp[8] = { 0x85, 0xC0, 0x0F, 0x84, 0x0B, 0x00, 0x00, 0x00 };
        static const uint8_t sc2_rep[8] = { 0x85, 0xC0, 0x0F, 0x85, 0x0B, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x004B26AAu, sc2_exp, sc2_rep, sizeof(sc2_exp));

        /* [SC9] */
        static const uint8_t sc9_exp[5] = { 0x3D, 0x16, 0x08, 0x00, 0x00 };
        static const uint8_t sc9_rep[5] = { 0x3D, 0x17, 0x08, 0x00, 0x00 };
        cf_patch_bytes(0x004B6E83u, sc9_exp, sc9_rep, sizeof(sc9_exp));

        /* [SC10] */
        static const uint8_t sc10_exp[7] = { 0x8B, 0x04, 0xC5, 0x2C, 0x98, 0x4F, 0x00 };
        static const uint8_t sc10_rep[7] = { 0x8B, 0x04, 0xC5, 0x30, 0x98, 0x4F, 0x00 };
        static const uintptr_t sc10_addrs[3] = { 0x004B88D8u, 0x004B88F0u, 0x004B890Bu };
        for (int i = 0; i < 3; ++i) cf_patch_bytes(sc10_addrs[i], sc10_exp, sc10_rep, sizeof(sc10_exp));

        /* [SC11] */
        static const uint8_t sc11_exp[7] = { 0x8B, 0x04, 0xC5, 0xB4, 0x98, 0x4F, 0x00 };
        static const uint8_t sc11_rep[7] = { 0x8B, 0x04, 0xC5, 0xB8, 0x98, 0x4F, 0x00 };
        static const uintptr_t sc11_addrs[3] = { 0x004B8A4Bu, 0x004B8A63u, 0x004B8A7Eu };
        for (int i = 0; i < 3; ++i) cf_patch_bytes(sc11_addrs[i], sc11_exp, sc11_rep, sizeof(sc11_exp));

        /* [SC12] */
        static const uint8_t sc12a_exp[8] = { 0x83, 0x3C, 0xC5, 0x28, 0x98, 0x4F, 0x00, 0x00 };
        static const uint8_t sc12a_rep[8] = { 0x83, 0x3C, 0xC5, 0x38, 0x98, 0x4F, 0x00, 0x00 };
        cf_patch_bytes(0x004B8D80u, sc12a_exp, sc12a_rep, sizeof(sc12a_exp));
        static const uint8_t sc12b_exp[7] = { 0x8B, 0x04, 0xC5, 0x28, 0x98, 0x4F, 0x00 };
        static const uint8_t sc12b_rep[7] = { 0x8B, 0x04, 0xC5, 0x38, 0x98, 0x4F, 0x00 };
        static const uintptr_t sc12b_addrs[4] = { 0x004B8D94u, 0x004B8DACu, 0x004B8DC7u, 0x004B8DE2u };
        for (int i = 0; i < 4; ++i) cf_patch_bytes(sc12b_addrs[i], sc12b_exp, sc12b_rep, sizeof(sc12b_exp));

        /* [SC13] */
        static const uint8_t sc13a_exp[8] = { 0x83, 0x3C, 0xC5, 0xB0, 0x98, 0x4F, 0x00, 0x00 };
        static const uint8_t sc13a_rep[8] = { 0x83, 0x3C, 0xC5, 0xC0, 0x98, 0x4F, 0x00, 0x00 };
        cf_patch_bytes(0x004B8F60u, sc13a_exp, sc13a_rep, sizeof(sc13a_exp));
        static const uint8_t sc13b_exp[7] = { 0x8B, 0x04, 0xC5, 0xB0, 0x98, 0x4F, 0x00 };
        static const uint8_t sc13b_rep[7] = { 0x8B, 0x04, 0xC5, 0xC0, 0x98, 0x4F, 0x00 };
        static const uintptr_t sc13b_addrs[4] = { 0x004B8F74u, 0x004B8F8Cu, 0x004B8FA7u, 0x004B8FC2u };
        for (int i = 0; i < 4; ++i) cf_patch_bytes(sc13b_addrs[i], sc13b_exp, sc13b_rep, sizeof(sc13b_exp));
    }
}
