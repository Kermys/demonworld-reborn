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

/*
 * [AI1] Root-cause fix for copmi AICommand cmds[15] stack buffer overflow.
 * Redirects cmds[] from [ebp-0x168] (15 slots) to a 256-slot static buffer (0x1800 B).
 */
static uint8_t cf_ai_cmds_buf[256 * 24];

/*
 * [SM1] Separate direction storage for Flammenwand (0x85C) arms so the hit-dedup loop
 * counter in [ebp-0x13C] never clobbers the wall propagation direction.
 */
static int32_t cf_fw_dir = 0;

/*
 * [AI2] DO_UNIT_NEW @ 0x00405858: right-shift turn list 0x604BC0, increment list_len (0x605510),
 * and clear done/acted arrays (0x605520 / 0x605380) indexed by new_uid instead of list index.
 */
void __cdecl cf_ai2_insert_unit_new(void) {
    int32_t new_uid = *(volatile int32_t *)0x004F9F30u;
    int16_t len     = *(volatile int16_t *)0x00605510u;
    int16_t idx     = *(volatile int16_t *)0x006056B0u;
    int16_t *list   = (int16_t *)0x00604BC0u;
    int16_t *done   = (int16_t *)0x00605520u;
    int16_t *acted  = (int16_t *)0x00605380u;

    if (len < 0 || len >= 991 || idx < 0 || idx >= len) return;
    for (int i = len - 1; i > idx; --i) {
        list[i + 1] = list[i];
    }
    list[idx + 1] = (int16_t)new_uid;
    *(volatile int16_t *)0x00605510u = (int16_t)(len + 1);
    if (new_uid >= 0 && new_uid < 200) {
        done[new_uid]  = 0;
        acted[new_uid] = 0;
    }
}

__attribute__((naked)) static void cf_ai2_unit_new_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _cf_ai2_insert_unit_new\n\t"
        "popal\n\t"
        "movl $0, -0x184(%%ebp)\n\t"
        "pushl $0x00405952\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [LV1] check_unit_level_up (0x00423270..0x004236DC):
 * Allocates only a 100-byte stack buffer at [ebp-0x68] for the level-up message and
 * appends bonus strings ("\nErhoehung der Reichweite" etc.) via unbounded strcat (0x4CB340).
 * When a unit with a long name (e.g. "Ritter vom Orden des Reinigenden Lichts") gains 2+
 * levels at once (e.g. killing a high-XP enemy hero/mage), strcat overflows saved EBP and
 * return address EIP -> instant 0xC0000005 crash (which Kampagne.exe treats as Defeat!).
 * Fix: redirect the 2 sprintf, 8 strcat, and 1 show_msg calls to a 1024-byte static buffer.
 */
static char g_cf_lvlup_buf[1024];

static int __cdecl cf_lv1_sprintf(char *unused_dst, const char *fmt,
                                  const char *a1, const char *a2, int a3, const char *a4) {
    (void)unused_dst;
    typedef int (__cdecl *orig_sprintf_fn)(char *, const char *, const char *, const char *, int, const char *);
    g_cf_lvlup_buf[0] = '\0';
    return ((orig_sprintf_fn)0x004CB240u)(g_cf_lvlup_buf, fmt, a1, a2, a3, a4);
}

static char *__cdecl cf_lv1_strcat(char *unused_dst, const char *src) {
    (void)unused_dst;
    if (!src) return g_cf_lvlup_buf;
    int cur = lstrlenA(g_cf_lvlup_buf);
    int rem = (int)sizeof(g_cf_lvlup_buf) - 1 - cur;
    if (rem > 0) {
        lstrcpynA(g_cf_lvlup_buf + cur, src, rem + 1);
    }
    return g_cf_lvlup_buf;
}

static void __cdecl cf_lv1_show_msg(char *unused_dst, int type, int x, int y) {
    (void)unused_dst;
    typedef void (__cdecl *orig_show_msg_fn)(const char *, int, int, int);
    ((orig_show_msg_fn)0x004B0EBAu)(g_cf_lvlup_buf, type, x, y);
}

static void cf_patch_call5(uintptr_t va, uintptr_t expected_target, uintptr_t new_target) {
    uint8_t *addr = (uint8_t *)va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return;
    if (addr[0] != 0xE8) return;
    int32_t cur_rel = (int32_t)((uint32_t)addr[1] | ((uint32_t)addr[2] << 8) |
                                ((uint32_t)addr[3] << 16) | ((uint32_t)addr[4] << 24));
    if ((uintptr_t)(va + 5u + (uintptr_t)cur_rel) != expected_target) return;
    DWORD old_prot = 0, dummy = 0;
    if (VirtualProtect(addr, 5, PAGE_EXECUTE_READWRITE, &old_prot)) {
        int32_t nrel = (int32_t)(new_target - (va + 5u));
        addr[1] = (uint8_t)(nrel & 0xFF);
        addr[2] = (uint8_t)((nrel >> 8) & 0xFF);
        addr[3] = (uint8_t)((nrel >> 16) & 0xFF);
        addr[4] = (uint8_t)((nrel >> 24) & 0xFF);
        VirtualProtect(addr, 5, old_prot, &dummy);
        FlushInstructionCache(GetCurrentProcess(), addr, 5);
    }
}

/*
 * [MV1] player_move_or_charge (0x0044465B) @ 0x00444B9E:
 * The clear-flags loop at 0x00444B27..0x00444B55 clobbers [ebp-0x14] (target_hex)
 * with loop counter i, exiting with [ebp-0x14] == map_tiles (0x005CF91C).
 * After pf_root(-uid-1), 0x00444B9E reads map[map_tiles].flags (OOB heap byte!)
 * instead of map[target_y * map_w + target_x].flags, randomly cancelling moves
 * with 0 AP spent whenever that adjacent heap byte has (byte & 0xC0) == 0.
 * Also falls back to [ebp-0xB4] (elem0_dest_hex) in case no living element sits at (0,0).
 */
int32_t __cdecl cf_mv1_resolve_target_hex(int32_t target_x, int32_t target_y, int32_t elem0_hex) {
    int32_t map_w = *(const int32_t *)0x005F1ED0u;
    int32_t map_h = *(const int32_t *)0x005F1ED4u;
    int32_t map_tiles = *(const int32_t *)0x005CF91Cu;
    const uint8_t *gmap = *(const uint8_t *const *)0x005B903Cu;
    if (!gmap || map_w <= 0 || map_h <= 0) return -1;

    if (target_x >= 0 && target_x < map_w && target_y >= 0 && target_y < map_h) {
        int32_t ahex = target_y * map_w + target_x;
        if (ahex >= 0 && ahex < map_tiles && (gmap[ahex * 10 + 3] & 0xC0u) != 0u) {
            return ahex;
        }
    }
    if (elem0_hex >= 0 && elem0_hex < map_tiles && (gmap[elem0_hex * 10 + 3] & 0xC0u) != 0u) {
        return elem0_hex;
    }
    return -1;
}

__attribute__((naked)) static void cf_mv1_target_hex_hook(void) {
    __asm__ __volatile__(
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "pushl -0xB4(%%ebp)\n\t"
        "pushl 0x10(%%ebp)\n\t"
        "pushl 0x0C(%%ebp)\n\t"
        "call _cf_mv1_resolve_target_hex\n\t"
        "addl $12, %%esp\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "testl %%eax, %%eax\n\t"
        "js 1f\n\t"
        "movl %%eax, -0x14(%%ebp)\n\t"
        "leal (%%eax,%%eax,4), %%eax\n\t"
        "pushl $0x00444BA4\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x00444BB9\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [MV2] player_move_or_charge (0x0044465B) @ 0x00444AE8..0x00444B27:
 * Before calling pathfind_reachable_hexes(-uid-1), the game sets g_charge_target_uid
 * (0x004F9ED4) by checking ONLY g_pf_enemy_map[anchor_hex]. When a wide multi-element
 * formation (e.g. 5-wide cavalry like Adlige Lanzenreiter) charges an enemy so that
 * flank/middle elements overlap the enemy while the anchor corner lands on an empty hex,
 * g_charge_target_uid is wrongly set to -1. pf_try_step (0x0049F322) then rejects the
 * charge step during the re-pathfind -> attack silently cancels with 0 AP spent!
 * Fix: check anchor_hex first, then scan all living elements of uid at (target_x, target_y).
 */
void __cdecl cf_mv2_set_charge_target(int32_t uid, int32_t target_x, int32_t target_y) {
    int32_t map_w = *(const int32_t *)0x005F1ED0u;
    int32_t map_h = *(const int32_t *)0x005F1ED4u;
    const uint8_t *enemy_map = *(const uint8_t *const *)0x005F87D0u;
    int16_t found = -1;

    if (enemy_map && map_w > 0 && map_h > 0) {
        if (target_x >= 0 && target_x < map_w && target_y >= 0 && target_y < map_h) {
            uint8_t e = enemy_map[target_y * map_w + target_x];
            if (e != 0xFFu && (int32_t)e != uid) {
                found = (int16_t)e;
            }
        }
        if (found < 0 && uid >= 0 && uid < 500) {
            const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
            int32_t n = (u[0x08] == 0x80u) ? 1 : (int32_t)u[0x06];
            if (n > 20) n = 20;
            const uint16_t *elem_ids = (const uint16_t *)(u + 0x4D);
            for (int32_t i = 0; i < n; ++i) {
                uint32_t eid = (uint32_t)elem_ids[i];
                const uint8_t *el = (const uint8_t *)(0x0054BCF8u + eid * 65u);
                int32_t dx = (int32_t)(*(const int16_t *)(el + 0x0F));
                int32_t dy = (int32_t)(*(const int16_t *)(el + 0x11));
                int32_t odd_adj = ((target_y & 1) && (dy & 1)) ? -1 : 0;
                int32_t ex = target_x + dx + odd_adj;
                int32_t ey = target_y + dy;
                if (ex >= 0 && ex < map_w && ey >= 0 && ey < map_h) {
                    uint8_t e = enemy_map[ey * map_w + ex];
                    if (e != 0xFFu && (int32_t)e != uid) {
                        found = (int16_t)e;
                        break;
                    }
                }
            }
        }
    }
    *(volatile int16_t *)0x004F9ED4u = found;
}

__attribute__((naked)) static void cf_mv2_charge_target_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl 0x10(%%ebp)\n\t"
        "pushl 0x0C(%%ebp)\n\t"
        "pushl 0x08(%%ebp)\n\t"
        "call _cf_mv2_set_charge_target\n\t"
        "addl $12, %%esp\n\t"
        "popal\n\t"
        "pushl $0x00444B27\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [AI5] pf_try_step @ 0x0049F5A9: saved old anchor (x, y) into g_pf_best_x/y (0x572BE0/E4)
 * instead of stepped anchor (new_x, new_y) computed via 0x4F9768/0x4F976A.
 */
__attribute__((naked)) static void cf_ai5_best_xy_hook(void) {
    __asm__ __volatile__(
        "movl 0x10(%%ebp), %%eax\n\t"
        "andl $1, %%eax\n\t"
        "shll $4, %%eax\n\t"
        "leal (%%eax,%%eax,2), %%eax\n\t"
        "movl 0x14(%%ebp), %%ecx\n\t"
        "movswl 0x004F9768(%%eax,%%ecx,4), %%eax\n\t"
        "addl 0x0C(%%ebp), %%eax\n\t"
        "movw %%ax, 0x00572BE0\n\t"
        "movswl 0x004F976A(,%%ecx,4), %%eax\n\t"
        "addl 0x10(%%ebp), %%eax\n\t"
        "movw %%ax, 0x00572BE4\n\t"
        "pushl $0x0049F5BB\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [SM6] Unheiliges Leben (0x897) @ 0x0041C52A..0x0041C583:
 * Revived element got hardcoded HP 150 (0x96) instead of U[target].max_hp (U+0x1D),
 * and flags copy + place_element (0x4AF2C1) operated on swapped-out old_id instead of dead_id.
 */
void __cdecl cf_sm6_revive_elem(int32_t target_uid, int32_t dead_elem_id) {
    if (target_uid < 0 || target_uid >= 500 || dead_elem_id <= 0 || dead_elem_id >= 0x1000) return;
    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)target_uid * 117u);
    uint8_t max_hp = u[0x1D];
    uint16_t elem0 = *(const uint16_t *)(u + 0x4D);
    uint8_t *e_dead = (uint8_t *)(0x0054BCF8u + (uint32_t)dead_elem_id * 65u);
    const uint8_t *e0 = (const uint8_t *)(0x0054BCF8u + (uint32_t)elem0 * 65u);
    *(int16_t *)(e_dead + 0x17) = (int16_t)max_hp;
    e_dead[0x04] = e0[0x04];
    typedef void (__cdecl *place_elem_fn_t)(int32_t);
    ((place_elem_fn_t)0x004AF2C1u)(dead_elem_id);
}

__attribute__((naked)) static void cf_sm6_revive_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl -0x144(%%ebp)\n\t"
        "pushl 0x005F0B44\n\t"
        "call _cf_sm6_revive_elem\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "pushl $0x0041C583\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [RB6] Scatter-ranged (ranged_type != 4, 7, 8) @ 0x00465CA2:
 * Return value (hit_uid) of beschuss was discarded instead of stored in 0x5F6530[25],
 * leaving kill-credit, morale check, rout, stance 'R' and MP packet 0x20 loop completely dead.
 */
void __cdecl cf_rb6_record_hit(int32_t hit_uid) {
    if (hit_uid < 0) return;
    int32_t *hits = (int32_t *)0x005F6530u;
    for (int i = 0; i < 25; ++i) {
        if (hits[i] == hit_uid) return;
        if (hits[i] == -1) {
            hits[i] = hit_uid;
            return;
        }
    }
}

__attribute__((naked)) static void cf_rb6_record_hit_hook(void) {
    __asm__ __volatile__(
        "movl $0x0041DDB0, %%eax\n\t"
        "call *%%eax\n\t"
        "addl $16, %%esp\n\t"
        "pushl %%eax\n\t"
        "call _cf_rb6_record_hit\n\t"
        "addl $4, %%esp\n\t"
        "pushl $0x00465C66\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [MP1] send_mp_packet @ 0x004BDB57: NULL dereference of g_mp_last_pkt (0x004FC7B8)
 * in the ACK resend loop. Jump to buffer-allocation path 0x004BDBFC when NULL.
 */
__attribute__((naked)) static void cf_mp1_nullcheck_hook(void) {
    __asm__ __volatile__(
        "movl 0x004FC7B8, %%eax\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "movl (%%eax), %%eax\n\t"
        "pushl $0x004BDB5E\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x004BDBFC\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [MP8] Packet 0x32 sub-command 0x21 (state == 0) @ 0x004BD083:
 * Sanitize network-supplied filename (basename only, reject "..", control & wildcard chars,
 * enforce MAX_PATH) before opening via dw1.exe's own CRT fopen (0x004CB530).
 */
void *__cdecl cf_mp8_open_save(char *path_buf) {
    const char *raw = (const char *)0x005F0A41u;
    char safe_name[128];
    size_t raw_len = 0;
    while (raw_len < 255 && raw[raw_len] != '\0') raw_len++;

    size_t start = 0;
    for (size_t i = 0; i < raw_len; ++i) {
        if (raw[i] == '\\' || raw[i] == '/' || raw[i] == ':') start = i + 1;
    }

    size_t out = 0;
    for (size_t i = start; i < raw_len && out < sizeof(safe_name) - 1; ++i) {
        unsigned char c = (unsigned char)raw[i];
        if (c < 0x20 || c == '<' || c == '>' || c == '"' || c == '|' || c == '?' || c == '*') {
            return NULL;
        }
        safe_name[out++] = (char)c;
    }
    safe_name[out] = '\0';

    if (out == 0 ||
        (out == 1 && safe_name[0] == '.') ||
        (out == 2 && safe_name[0] == '.' && safe_name[1] == '.')) {
        return NULL;
    }
    for (size_t i = 0; i + 1 < out; ++i) {
        if (safe_name[i] == '.' && safe_name[i + 1] == '.') return NULL;
    }

    lstrcpyA((char *)0x005FA040u, safe_name);

    typedef void (__cdecl *get_path_fn_t)(const char *, char *);
    path_buf[0] = '\0';
    ((get_path_fn_t)0x00451464u)((const char *)0x004FCD3Cu, path_buf);

    size_t dir_len = (size_t)lstrlenA(path_buf);
    if (dir_len + out >= MAX_PATH) return NULL;
    if (dir_len > 0 && path_buf[dir_len - 1] != '\\' && path_buf[dir_len - 1] != '/') {
        if (dir_len + 1 + out >= MAX_PATH) return NULL;
        path_buf[dir_len++] = '\\';
    }
    lstrcpyA(path_buf + dir_len, safe_name);

    typedef void *(__cdecl *dw1_fopen_fn_t)(const char *, const char *);
    return ((dw1_fopen_fn_t)0x004CB530u)(path_buf, (const char *)0x004FCD50u);
}

__attribute__((naked)) static void cf_mp8_open_save_hook(void) {
    __asm__ __volatile__(
        "subl $4, %%esp\n\t"
        "pushal\n\t"
        "leal -0x210(%%ebp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _cf_mp8_open_save\n\t"
        "addl $4, %%esp\n\t"
        "movl %%eax, 32(%%esp)\n\t"
        "popal\n\t"
        "popl %%eax\n\t"
        "movl %%eax, 0x004FC8D8\n\t"
        "testl %%eax, %%eax\n\t"
        "jz 1f\n\t"
        "pushl $0x004BD0DE\n\t"
        "ret\n\t"
        "1:\n\t"
        "movl $0, 0x004FC8D0\n\t"
        "pushl $0x004BD206\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [MP13] mp_deferred_worker Job 7 @ 0x004BEBC5:
 * If file size is an exact multiple of 256 bytes (or 0), state=2 (EOF close) was never sent.
 * Send a 0-byte state=2 packet whenever fread hits EOF and packet state != 2.
 */
void __cdecl cf_mp13_send_eof_if_needed(void) {
    volatile uint32_t *state = (volatile uint32_t *)0x005F0A35u;
    if (*state != 2u) {
        *(volatile uint8_t  *)0x005F0A28u = 0x32u;
        *(volatile uint32_t *)0x005F0A2Du = 0x21u;
        *(volatile uint32_t *)0x005F0A3Du = 0u;
        *state = 2u;
        typedef void (__cdecl *send_mp_fn_t)(void *, int32_t);
        ((send_mp_fn_t)0x004BDA89u)((void *)0x005F0A28u, 0);
    }
}

__attribute__((naked)) static void cf_mp13_eof_close_hook(void) {
    __asm__ __volatile__(
        "cmpl $0, -0x110(%%ebp)\n\t"
        "jg 1f\n\t"
        "pushal\n\t"
        "call _cf_mp13_send_eof_if_needed\n\t"
        "popal\n\t"
        "pushl $0x004BEC4B\n\t"
        "ret\n\t"
        "1:\n\t"
        "pushl $0x004BEBD2\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [RB15] Ranged targeting cone max_r cutoff @ 0x00495EBB & 0x00495F41:
 * Original computed max_r = U[uid].long_range * 2 + 20, which equals 20 when
 * long_range (+0x29) == 0 — cutting off hexes 21..24 for short_range=12 units
 * (Dorthiven Warden, Borak Urkor, Adlige Langbogenschuetzen) and 21..30 for
 * short_range=15 units (Altar). Computes max(sr, mr, lr) * 2 + 20 instead.
 */
int32_t __cdecl cf_rb15_ranged_max_r(int32_t uid) {
    if (uid < 0 || uid >= 256) return 20;
    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
    int32_t sr = (int32_t)u[0x25];
    int32_t mr = (int32_t)u[0x27];
    int32_t lr = (int32_t)u[0x29];
    int32_t best = lr;
    if (mr > best) best = mr;
    if (sr > best) best = sr;
    return best * 2 + 20;
}

__attribute__((naked)) static void cf_rb15_single_hook(void) {
    __asm__ __volatile__(
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "pushl -0x0C(%%ebp)\n\t"
        "call _cf_rb15_ranged_max_r\n\t"
        "addl $4, %%esp\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "pushl $0x00495ECC\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

__attribute__((naked)) static void cf_rb15_multi_hook(void) {
    __asm__ __volatile__(
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "pushl -0x0C(%%ebp)\n\t"
        "call _cf_rb15_ranged_max_r\n\t"
        "addl $4, %%esp\n\t"
        "popl %%edx\n\t"
        "popl %%ecx\n\t"
        "pushl $0x00495F52\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [AI17] AI ranged targeting cone @ 0x004AD94D (mark_ranged_cone):
 * All 3 AI callers (0x409D40, 0x409E72 in was_soll_ich_tun & 0x41362B in microcode)
 * passed consecutive StaticUnit bytes (+0x25, +0x26, +0x27, +0x28) — i.e.,
 * short_range, short_power, med_range, med_power — instead of (sr, mr, lr, max_r).
 * Whenever short_power < short_range (e.g. Gefolge der Ritter, Langbogenschuetzen,
 * Berittene Bogenschuetzen), 0x004AD94D clamped r2=r3=r4=r1, completely discarding
 * med_range & long_range! For mode == 0 and standard ranged units (rt 1/2/3/53),
 * substitute the true (sr*2, mr*2, lr*2) bands while leaving artillery untouched.
 */
void __cdecl cf_ai17_fix_ranged_cone_args(int32_t *frame_ebp) {
    int32_t uid  = frame_ebp[2]; /* [ebp+0x08] */
    int32_t mode = frame_ebp[3]; /* [ebp+0x0C] */
    if (mode != 0 || uid < 0 || uid >= 500) return;
    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
    uint8_t rt = u[0x24];
    if (rt != 1 && rt != 2 && rt != 3 && rt != 53) return;
    int32_t sr = (int32_t)u[0x25] * 2;
    int32_t mr = (int32_t)u[0x27] * 2;
    int32_t lr = (int32_t)u[0x29] * 2;
    if (mr < sr) mr = sr;
    if (lr < mr) lr = mr;
    frame_ebp[4] = sr; /* [ebp+0x10] r1 */
    frame_ebp[5] = mr; /* [ebp+0x14] r2 */
    frame_ebp[6] = lr; /* [ebp+0x18] r3 */
    frame_ebp[7] = lr; /* [ebp+0x1C] r4 */
}

__attribute__((naked)) static void cf_ai17_ranged_cone_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl %%ebp\n\t"
        "call _cf_ai17_fix_ranged_cone_args\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "movl 0x10(%%ebp), %%eax\n\t"
        "cmpl %%eax, 0x14(%%ebp)\n\t"
        "pushl $0x004AD953\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/*
 * [AI18] AI archer shoot-in-place target selector @ 0x0040A484 (was_soll_ich_tun):
 * Original archer block (0x40A484..0x40A714) only checked g_ai_targets[0] without
 * verifying LOS, and repeatedly emitted DO_DIR / DO_FORM(0x02 <-> 0x08) / DO_GO_SLOW
 * instead of firing — causing ranged units like "Gefolge der Ritter" to spin/wander
 * even when enemies stood in range with clear LOS.
 * Scans g_ai_targets[0..9] for the best in-range enemy with verified LOS (0x004B04B2)
 * and emits DO_SHOOT directly, falling back to original advance logic if none is shootable.
 */
typedef int (__cdecl *fn_dw1_los_raycast)(int att_uid, int att_elem, int tx, int ty, int def_elem);

typedef struct {
    int32_t uid;
    int32_t score;
    int32_t dir;
    int32_t dist;
    int32_t x;
    int32_t y;
} cf_ai_target_t;

typedef struct {
    int16_t x;
    int16_t y;
    int32_t half_round;
} cf_ai_mem_t;

static cf_ai_mem_t g_ai_last_seen[500];

int __cdecl cf_ai18_archer_pick_shot(int32_t *frame_ebp) {
    int32_t uid       = frame_ebp[2];  /* [ebp+0x08] */
    uint8_t *cmds     = (uint8_t *)(uintptr_t)frame_ebp[3]; /* [ebp+0x0C] */
    int32_t *cmd_cnt  = (int32_t *)(uintptr_t)frame_ebp[4]; /* [ebp+0x10] */
    int32_t max_range = frame_ebp[-4]; /* [ebp-0x10] */

    if (uid < 0 || uid >= 500 || !cmds || !cmd_cnt || *cmd_cnt >= 14 || max_range <= 0) return 0;

    const uint8_t *u = (const uint8_t *)(0x0056C628u + (uint32_t)uid * 117u);
    uint8_t rt = u[0x24];
    if (rt != 1 && rt != 2 && rt != 3 && rt != 53) return 0;
    if (u[0x06] == 0 || (u[0x39] & 0x03u) != 0) return 0;

    const uint8_t *fog_map = *(const uint8_t *const *)0x0054BCE4u;
    int32_t map_w = *(const int32_t *)0x005F1ED0u;
    if (!fog_map || map_w <= 0) return 0;

    const cf_ai_target_t *tgts = (const cf_ai_target_t *)0x00604D50u;
    fn_dw1_los_raycast los_fn = (fn_dw1_los_raycast)0x004B04B2u;
    int32_t max_hex = max_range * 2;

    int32_t best_uid   = -1;
    int32_t best_score = -2147483647;
    int32_t best_dist  = 999999;

    int att_count = (int)u[0x06];
    if (att_count > 20) att_count = 20;

    int32_t cur_hr = *(volatile int32_t *)0x004F97F8u;
    for (int t = 0; t < 10; ++t) {
        int32_t tuid = tgts[t].uid;
        if (tuid >= 0 && tuid < 500) {
            g_ai_last_seen[tuid].x = (int16_t)tgts[t].x;
            g_ai_last_seen[tuid].y = (int16_t)tgts[t].y;
            g_ai_last_seen[tuid].half_round = cur_hr;
        }
    }

    for (int t = 0; t < 10; ++t) {
        int32_t tuid = tgts[t].uid;
        if (tuid < 0 || tuid >= 500) continue;
        if (tgts[t].dist > max_hex) continue;

        const uint8_t *tu = (const uint8_t *)(0x0056C628u + (uint32_t)tuid * 117u);
        int def_count = (int)tu[0x06];
        if (def_count == 0) continue;
        if (def_count > 20) def_count = 20;

        /* Check LOS across ALL living attacker & defender elements (handles cliff-edge peeking!) */
        int has_los = 0;
        for (int i = 0; i < att_count && !has_los; ++i) {
            int16_t ae = *(const int16_t *)(u + 0x4Du + (uint32_t)i * 2u);
            if (ae <= 0) continue;
            const uint8_t *ae_rec = (const uint8_t *)(0x0054BCF0u + (uint32_t)(uint16_t)ae * 65u);
            if (*(const int16_t *)(ae_rec + 0x1Fu) < 0) continue;
            for (int j = 0; j < def_count; ++j) {
                int16_t de = *(const int16_t *)(tu + 0x4Du + (uint32_t)j * 2u);
                if (de <= 0) continue;
                const uint8_t *de_rec = (const uint8_t *)(0x0054BCF0u + (uint32_t)(uint16_t)de * 65u);
                if (*(const int16_t *)(de_rec + 0x1Fu) < 0) continue; /* dead element */
                if (los_fn(uid, (int)ae, 0, 0, (int)de) > 0) {
                    has_los = 1;
                    break;
                }
            }
        }
        if (!has_los) continue;

        if (best_uid < 0 || tgts[t].score > best_score ||
            (tgts[t].score == best_score && tgts[t].dist < best_dist)) {
            best_uid   = tuid;
            best_score = tgts[t].score;
            best_dist  = tgts[t].dist;
        }
    }

    if (best_uid >= 0) {
        /* Emit DO_SHOOT (opcode 3) directly without wasting AP on DO_DIR / DO_FORM twitching */
        int32_t n = *cmd_cnt;
        int32_t *slot = (int32_t *)(cmds + (uint32_t)n * 24u);
        slot[4] = best_uid; /* +0x10 target_uid */
        slot[5] = 3;        /* +0x14 opcode = DO_SHOOT */
        *cmd_cnt = n + 1;
        return 1;
    }

    /*
     * If g_ai_targets[0] IS within max_hex but completely blocked by a cliff/hill/forest
     * (0 elements have LOS), do NOT fall through to 0x40A484 (which would emit DO_SHOOT
     * into the cliff and waste the turn standing idle!). Emit DO_GO_SLOW (0x0F) instead
     * so the ranged unit repositions around the obstacle for a clear line of fire.
     */
    if (tgts[0].uid >= 0 && tgts[0].uid < 500 && tgts[0].dist <= max_hex) {
        int32_t n = *cmd_cnt;
        int32_t *slot = (int32_t *)(cmds + (uint32_t)n * 24u);
        slot[0] = tgts[0].x;   /* +0x00 tx */
        slot[1] = tgts[0].y;   /* +0x04 ty */
        slot[2] = tgts[0].dir; /* +0x08 dir */
        slot[3] = 0;           /* +0x0C param */
        slot[4] = tgts[0].uid; /* +0x10 target_uid */
        slot[5] = 0x0F;        /* +0x14 opcode = DO_GO_SLOW (reposition around cover) */
        *cmd_cnt = n + 1;
        return 1;
    }

    /*
     * Lightweight AI Last-Seen Memory: if no enemy is currently visible (e.g. target
     * retreated behind a cliff/forest), remember enemies seen within the last 4 turns
     * (8 half-rounds) within max_hex + 14 hexes and advance toward their last-known hex!
     */
    if (tgts[0].uid < 0 && cur_hr > 0) {
        int32_t ux = (int32_t)(*(const uint16_t *)(u + 0x49u));
        int32_t uy = (int32_t)(*(const uint16_t *)(u + 0x4Bu));
        uint8_t my_own = u[0x01];
        int32_t total_u = *(volatile int32_t *)0x004F8048u;
        if (total_u > 500) total_u = 500;
        int32_t mem_uid = -1;
        int32_t mem_best_d2 = (max_hex + 14) * (max_hex + 14);
        for (int32_t e = 0; e < total_u; ++e) {
            if (g_ai_last_seen[e].half_round <= 0) continue;
            if (cur_hr - g_ai_last_seen[e].half_round > 8) continue;
            const uint8_t *eu = (const uint8_t *)(0x0056C628u + (uint32_t)e * 117u);
            if (eu[0x01] == my_own || eu[0x06] == 0) continue;
            int32_t dx = (int32_t)g_ai_last_seen[e].x - ux;
            int32_t dy = (int32_t)g_ai_last_seen[e].y - uy;
            int32_t d2 = dx * dx + dy * dy;
            if (d2 > 0 && d2 < mem_best_d2) {
                mem_best_d2 = d2;
                mem_uid = e;
            }
        }
        if (mem_uid >= 0) {
            int32_t n = *cmd_cnt;
            int32_t *slot = (int32_t *)(cmds + (uint32_t)n * 24u);
            slot[0] = (int32_t)g_ai_last_seen[mem_uid].x;
            slot[1] = (int32_t)g_ai_last_seen[mem_uid].y;
            slot[2] = (int32_t)u[0x45];
            slot[3] = 0;
            slot[4] = mem_uid;
            slot[5] = 0x0F; /* DO_GO_SLOW toward last-known position */
            *cmd_cnt = n + 1;
            return 1;
        }
    }

    return 0;
}

__attribute__((naked)) static void cf_ai18_archer_shoot_hook(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl %%ebp\n\t"
        "call _cf_ai18_archer_pick_shot\n\t"
        "addl $4, %%esp\n\t"
        "testl %%eax, %%eax\n\t"
        "jnz 1f\n\t"
        "popal\n\t"
        "movl -0x08(%%ebp), %%eax\n\t"
        "addl %%eax, %%eax\n\t"
        "cmpl %%eax, 0x00604D5C\n\t"
        "pushl $0x0040A48F\n\t"
        "ret\n\t"
        "1:\n\t"
        "popal\n\t"
        "pushl $0x0040A714\n\t"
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

        /* [RB6] 0x00465CA2: record scatter-ranged beschuss hit_uid in 0x5F6530[25] */
        static const uint8_t rb6_exp[8] = { 0xE8, 0x09, 0x81, 0xFB, 0xFF, 0x83, 0xC4, 0x10 };
        cf_install_jmp(0x00465CA2u, rb6_exp, sizeof(rb6_exp), (uintptr_t)&cf_rb6_record_hit_hook);

        /* [RB3] Eliminate double-added ranged_skill (U+0x10) in mortar & cannon */
        static const uint8_t rb3_nop7[7] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
        static const uint8_t rb3_mortar_exp[7] = { 0x8A, 0x94, 0xC0, 0x38, 0xC6, 0x56, 0x00 };
        cf_patch_bytes(0x004669ECu, rb3_mortar_exp, rb3_nop7, sizeof(rb3_nop7));
        static const uint8_t rb3_cannon_exp[7] = { 0x8A, 0x8C, 0xC0, 0x38, 0xC6, 0x56, 0x00 };
        cf_patch_bytes(0x00466FC8u, rb3_cannon_exp, rb3_nop7, sizeof(rb3_nop7));
        cf_patch_bytes(0x0046722Au, rb3_cannon_exp, rb3_nop7, sizeof(rb3_nop7));
        cf_patch_bytes(0x00467309u, rb3_cannon_exp, rb3_nop7, sizeof(rb3_nop7));

        /* [RB9] 0x004B0E92: forest LOS budget==0 jumped to return 1 (clear) -> return 0 (blocked) */
        static const uint8_t rb9_exp[5] = { 0xE9, 0x14, 0x00, 0x00, 0x00 };
        static const uint8_t rb9_rep[5] = { 0x31, 0xC0, 0xEB, 0x1F, 0x90 }; /* xor eax,eax; jmp +0x1f (0x4b0eb5); nop */
        cf_patch_bytes(0x004B0E92u, rb9_exp, rb9_rep, sizeof(rb9_exp));

        /* [RB15] 0x00495EBB & 0x00495F41: ranged targeting cone max_r = max(sr,mr,lr)*2 + 20 */
        static const uint8_t rb15_exp[17] = {
            0x8A, 0x8C, 0xC0, 0x51, 0xC6, 0x56, 0x00,
            0x8D, 0x04, 0x4D, 0x00, 0x00, 0x00, 0x00,
            0x83, 0xC0, 0x14
        };
        cf_install_jmp(0x00495EBBu, rb15_exp, sizeof(rb15_exp), (uintptr_t)&cf_rb15_single_hook);
        cf_install_jmp(0x00495F41u, rb15_exp, sizeof(rb15_exp), (uintptr_t)&cf_rb15_multi_hook);

        /* [AI17] 0x004AD94D: fix AI ranged targeting cone passing short_power/med_power as r2/r4 */
        static const uint8_t ai17_exp[6] = { 0x8B, 0x45, 0x10, 0x39, 0x45, 0x14 };
        cf_install_jmp(0x004AD94Du, ai17_exp, sizeof(ai17_exp), (uintptr_t)&cf_ai17_ranged_cone_hook);

        /* [AI18] 0x0040A484: AI archers shoot best in-range LOS target instead of twitching DO_DIR/DO_FORM */
        static const uint8_t ai18_exp[11] = {
            0x8B, 0x45, 0xF8, 0x03, 0xC0, 0x39, 0x05, 0x5C, 0x4D, 0x60, 0x00
        };
        cf_install_jmp(0x0040A484u, ai18_exp, sizeof(ai18_exp), (uintptr_t)&cf_ai18_archer_shoot_hook);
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

        /* [SM1] 0x0041B43E..0x0041B812: redirect Flammenwand direction to cf_fw_dir */
        {
            uint32_t fw_va = (uint32_t)(uintptr_t)&cf_fw_dir;
            uint8_t fw_w_edx[6] = { 0x89, 0x15, (uint8_t)fw_va, (uint8_t)(fw_va >> 8), (uint8_t)(fw_va >> 16), (uint8_t)(fw_va >> 24) };
            uint8_t fw_r_ecx[6] = { 0x8B, 0x0D, (uint8_t)fw_va, (uint8_t)(fw_va >> 8), (uint8_t)(fw_va >> 16), (uint8_t)(fw_va >> 24) };
            uint8_t fw_r_eax[6] = { 0xA1, (uint8_t)fw_va, (uint8_t)(fw_va >> 8), (uint8_t)(fw_va >> 16), (uint8_t)(fw_va >> 24), 0x90 };
            static const uint8_t fw_w_exp[6] = { 0x89, 0x95, 0xC4, 0xFE, 0xFF, 0xFF };
            static const uint8_t fw_c_exp[6] = { 0x8B, 0x8D, 0xC4, 0xFE, 0xFF, 0xFF };
            static const uint8_t fw_a_exp[6] = { 0x8B, 0x85, 0xC4, 0xFE, 0xFF, 0xFF };
            if (cf_bytes_match((const uint8_t *)0x0041B43Eu, fw_w_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B452u, fw_c_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B46Cu, fw_a_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B583u, fw_c_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B597u, fw_a_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B6B9u, fw_w_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B6CDu, fw_c_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B6E7u, fw_a_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B7FEu, fw_c_exp, 6) &&
                cf_bytes_match((const uint8_t *)0x0041B812u, fw_a_exp, 6)) {
                cf_patch_bytes(0x0041B43Eu, fw_w_exp, fw_w_edx, 6);
                cf_patch_bytes(0x0041B452u, fw_c_exp, fw_r_ecx, 6);
                cf_patch_bytes(0x0041B46Cu, fw_a_exp, fw_r_eax, 6);
                cf_patch_bytes(0x0041B583u, fw_c_exp, fw_r_ecx, 6);
                cf_patch_bytes(0x0041B597u, fw_a_exp, fw_r_eax, 6);
                cf_patch_bytes(0x0041B6B9u, fw_w_exp, fw_w_edx, 6);
                cf_patch_bytes(0x0041B6CDu, fw_c_exp, fw_r_ecx, 6);
                cf_patch_bytes(0x0041B6E7u, fw_a_exp, fw_r_eax, 6);
                cf_patch_bytes(0x0041B7FEu, fw_c_exp, fw_r_ecx, 6);
                cf_patch_bytes(0x0041B812u, fw_a_exp, fw_r_eax, 6);
            }
        }

        /* [SM2] 0x0041C12A: Wahnsinn (0x88D) rand() % 7 -> % 6 (fixes OOB hex direction 6) */
        static const uint8_t sm2_exp[5] = { 0xB9, 0x07, 0x00, 0x00, 0x00 };
        static const uint8_t sm2_rep[5] = { 0xB9, 0x06, 0x00, 0x00, 0x00 };
        cf_patch_bytes(0x0041C12Au, sm2_exp, sm2_rep, sizeof(sm2_exp));

        /* [SM6] 0x0041C52A: Unheiliges Leben (0x897) max_hp + copy flags/place_element(dead_id) */
        static const uint8_t sm6_exp[21] = {
            0x8B, 0x85, 0xBC, 0xFE, 0xFF, 0xFF,
            0x8B, 0xC8, 0xC1, 0xE0, 0x06,
            0x66, 0xC7, 0x84, 0x08, 0x0F, 0xBD, 0x54, 0x00, 0x96, 0x00
        };
        cf_install_jmp(0x0041C52Au, sm6_exp, sizeof(sm6_exp), (uintptr_t)&cf_sm6_revive_hook);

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
        /* [AI1] Root-cause cmds[15] stack overflow -> static 256-slot cf_ai_cmds_buf */
        {
            struct ai1_read_site { uintptr_t va; uint8_t is_cmp; uint8_t field_off; uint8_t imm8; };
            static const struct ai1_read_site ai1_reads[35] = {
                { 0x00403063u, 0, 0x14u, 0x00u }, { 0x00403081u, 0, 0x10u, 0x00u },
                { 0x00403097u, 0, 0x14u, 0x00u }, { 0x004032FAu, 0, 0x04u, 0x00u },
                { 0x0040330Bu, 0, 0x00u, 0x00u }, { 0x00403361u, 0, 0x04u, 0x00u },
                { 0x00403372u, 0, 0x00u, 0x00u }, { 0x0040341Bu, 1, 0x14u, 0x02u },
                { 0x00403533u, 0, 0x04u, 0x00u }, { 0x00403544u, 0, 0x00u, 0x00u },
                { 0x004035E1u, 0, 0x04u, 0x00u }, { 0x004035F2u, 0, 0x00u, 0x00u },
                { 0x0040363Au, 0, 0x08u, 0x00u }, { 0x00403814u, 0, 0x00u, 0x00u },
                { 0x0040382Au, 0, 0x04u, 0x00u }, { 0x00403913u, 1, 0x14u, 0x01u },
                { 0x0040392Au, 1, 0x14u, 0x0Fu }, { 0x004039BEu, 1, 0x14u, 0x01u },
                { 0x004039D5u, 1, 0x14u, 0x0Fu }, { 0x00403A09u, 1, 0x14u, 0x0Fu },
                { 0x00403AA3u, 0, 0x08u, 0x00u }, { 0x00404026u, 0, 0x0Cu, 0x00u },
                { 0x00404037u, 0, 0x04u, 0x00u }, { 0x00404048u, 0, 0x00u, 0x00u },
                { 0x00404315u, 0, 0x00u, 0x00u }, { 0x0040432Bu, 0, 0x04u, 0x00u },
                { 0x004043D2u, 0, 0x0Cu, 0x00u }, { 0x004043E3u, 0, 0x04u, 0x00u },
                { 0x004043F4u, 0, 0x00u, 0x00u }, { 0x00404419u, 0, 0x0Cu, 0x00u },
                { 0x0040445Bu, 0, 0x04u, 0x00u }, { 0x0040446Cu, 0, 0x00u, 0x00u },
                { 0x0040448Bu, 0, 0x0Cu, 0x00u }, { 0x004044CBu, 0, 0x0Cu, 0x00u },
                { 0x00404512u, 0, 0x08u, 0x00u }
            };
            static const uint8_t ai1_sz_exp[5]  = { 0x68, 0x68, 0x01, 0x00, 0x00 };
            static const uint8_t ai1_sz_rep[5]  = { 0x68, 0x00, 0x18, 0x00, 0x00 };
            static const uint8_t ai1_lea_exp[6] = { 0x8D, 0x85, 0x98, 0xFE, 0xFF, 0xFF };
            static const uint8_t ai1_lim_exp[7] = { 0x83, 0xBD, 0x7C, 0xFE, 0xFF, 0xFF, 0x0F };
            static const uint8_t ai1_lim_rep[7] = { 0x83, 0xBD, 0x7C, 0xFE, 0xFF, 0xFF, 0x7F };

            int ok = cf_bytes_match((const uint8_t *)0x00402E86u, ai1_sz_exp, 5)
                  && cf_bytes_match((const uint8_t *)0x00402E8Du, ai1_lea_exp, 6)
                  && cf_bytes_match((const uint8_t *)0x00402EA3u, ai1_lea_exp, 6)
                  && cf_bytes_match((const uint8_t *)0x00402EC2u, ai1_lim_exp, 7);
            for (int i = 0; ok && i < 35; ++i) {
                int32_t disp = (int32_t)ai1_reads[i].field_off - 0x168;
                uint32_t du = (uint32_t)disp;
                uint8_t exp[8];
                exp[0] = ai1_reads[i].is_cmp ? 0x83 : 0x8B;
                exp[1] = ai1_reads[i].is_cmp ? 0xBC : 0x84;
                exp[2] = 0xC5;
                exp[3] = (uint8_t)(du & 0xFF);
                exp[4] = (uint8_t)((du >> 8) & 0xFF);
                exp[5] = (uint8_t)((du >> 16) & 0xFF);
                exp[6] = (uint8_t)((du >> 24) & 0xFF);
                exp[7] = ai1_reads[i].imm8;
                ok = cf_bytes_match((const uint8_t *)ai1_reads[i].va, exp, ai1_reads[i].is_cmp ? 8u : 7u);
            }
            if (ok) {
                uint32_t base_va = (uint32_t)(uintptr_t)cf_ai_cmds_buf;
                uint8_t lea_rep[6] = {
                    0xB8,
                    (uint8_t)(base_va & 0xFF), (uint8_t)((base_va >> 8) & 0xFF),
                    (uint8_t)((base_va >> 16) & 0xFF), (uint8_t)((base_va >> 24) & 0xFF),
                    0x90
                };
                cf_patch_bytes(0x00402E86u, ai1_sz_exp, ai1_sz_rep, 5);
                cf_patch_bytes(0x00402E8Du, ai1_lea_exp, lea_rep, 6);
                cf_patch_bytes(0x00402EA3u, ai1_lea_exp, lea_rep, 6);
                cf_patch_bytes(0x00402EC2u, ai1_lim_exp, ai1_lim_rep, 7);
                for (int i = 0; i < 35; ++i) {
                    int32_t disp = (int32_t)ai1_reads[i].field_off - 0x168;
                    uint32_t du = (uint32_t)disp;
                    uint32_t addr_va = base_va + ai1_reads[i].field_off;
                    uint8_t exp[8], rep[8];
                    exp[0] = ai1_reads[i].is_cmp ? 0x83 : 0x8B;
                    exp[1] = ai1_reads[i].is_cmp ? 0xBC : 0x84;
                    exp[2] = 0xC5;
                    exp[3] = (uint8_t)(du & 0xFF);
                    exp[4] = (uint8_t)((du >> 8) & 0xFF);
                    exp[5] = (uint8_t)((du >> 16) & 0xFF);
                    exp[6] = (uint8_t)((du >> 24) & 0xFF);
                    exp[7] = ai1_reads[i].imm8;
                    rep[0] = exp[0];
                    rep[1] = ai1_reads[i].is_cmp ? 0x3C : 0x04;
                    rep[2] = 0xC5;
                    rep[3] = (uint8_t)(addr_va & 0xFF);
                    rep[4] = (uint8_t)((addr_va >> 8) & 0xFF);
                    rep[5] = (uint8_t)((addr_va >> 16) & 0xFF);
                    rep[6] = (uint8_t)((addr_va >> 24) & 0xFF);
                    rep[7] = ai1_reads[i].imm8;
                    cf_patch_bytes(ai1_reads[i].va, exp, rep, ai1_reads[i].is_cmp ? 8u : 7u);
                }
            }
        }

        /* [AI2] 0x00405858: DO_UNIT_NEW turn-list len++ & done/acted indexed by new_uid */
        static const uint8_t ai2_exp[7] = { 0x0F, 0xBF, 0x05, 0x10, 0x55, 0x60, 0x00 };
        cf_install_jmp(0x00405858u, ai2_exp, sizeof(ai2_exp), (uintptr_t)&cf_ai2_unit_new_hook);

        /* [AI3] */
        static const uint8_t ai3a_exp[5] = { 0x8B, 0x45, 0xB8, 0x8B, 0xC8 }; /* mov eax,[ebp-0x48]; mov ecx,eax */
        static const uint8_t ai3b_exp[5] = { 0x8B, 0x45, 0xB8, 0x8B, 0xD0 }; /* mov eax,[ebp-0x48]; mov edx,eax */
        cf_install_jmp(0x00407839u, ai3a_exp, sizeof(ai3a_exp), (uintptr_t)&cf_ai3_self_bp_hook1);
        cf_install_jmp(0x00407879u, ai3b_exp, sizeof(ai3b_exp), (uintptr_t)&cf_ai3_self_bp_hook2);

        /* [AI5] 0x0049F5A9: pf_try_step stores stepped anchor (new_x, new_y) in g_pf_best_x/y */
        static const uint8_t ai5_exp[18] = {
            0x8B, 0x45, 0x0C, 0x66, 0xA3, 0xE0, 0x2B, 0x57, 0x00,
            0x8B, 0x45, 0x10, 0x66, 0xA3, 0xE4, 0x2B, 0x57, 0x00
        };
        cf_install_jmp(0x0049F5A9u, ai5_exp, sizeof(ai5_exp), (uintptr_t)&cf_ai5_best_xy_hook);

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

    /*
     * [MP1, MP8, MP13] Chapter 07 DirectPlay Multiplayer & Savegame-Transfer fixes:
     *   [MP1]  0x004BDB57: NULL-check g_mp_last_pkt (0x4FC7B8) before resend deref
     *   [MP8]  0x004BD083: sanitize network filename (path traversal & overflow) in 0x32/0x21
     *   [MP13] 0x004BEBC5: send final state=2 (chunk_len=0) packet when file size % 256 == 0
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "MultiplayerBugsBeheben", 1, ini_path) != 0) {
        /* [MP1] */
        static const uint8_t mp1_exp[7] = { 0xA1, 0xB8, 0xC7, 0x4F, 0x00, 0x8B, 0x00 };
        cf_install_jmp(0x004BDB57u, mp1_exp, sizeof(mp1_exp), (uintptr_t)&cf_mp1_nullcheck_hook);

        /* [MP8] */
        static const uint8_t mp8_exp[8] = { 0xB8, 0x28, 0x0A, 0x5F, 0x00, 0x83, 0xC0, 0x19 };
        cf_install_jmp(0x004BD083u, mp8_exp, sizeof(mp8_exp), (uintptr_t)&cf_mp8_open_save_hook);

        /* [MP13] */
        static const uint8_t mp13_exp[13] = {
            0x83, 0xBD, 0xF0, 0xFE, 0xFF, 0xFF, 0x00,
            0x0F, 0x8E, 0x79, 0x00, 0x00, 0x00
        };
        cf_install_jmp(0x004BEBC5u, mp13_exp, sizeof(mp13_exp), (uintptr_t)&cf_mp13_eof_close_hook);
    }

    /*
     * [LV1] Fix 100-byte stack buffer overflow in check_unit_level_up (0x00423391..0x004236C7):
     * Long unit names gaining 2+ levels (e.g. killing an enemy hero/mage) overflowed [ebp-0x68]
     * via strcat, smashing EBP/EIP ("hwei"/"te\0\0" from "Reichweite") -> crash -> Defeat!
     */
    {
        cf_patch_call5(0x00423391u, 0x004CB240u, (uintptr_t)&cf_lv1_sprintf);
        cf_patch_call5(0x004233E0u, 0x004CB240u, (uintptr_t)&cf_lv1_sprintf);
        static const uintptr_t lv1_strcat_sites[8] = {
            0x00423433u, 0x00423463u, 0x00423493u, 0x004234E2u,
            0x00423585u, 0x004235FFu, 0x00423662u, 0x00423688u
        };
        for (int i = 0; i < 8; ++i) {
            cf_patch_call5(lv1_strcat_sites[i], 0x004CB340u, (uintptr_t)&cf_lv1_strcat);
        }
        cf_patch_call5(0x004236C7u, 0x004B0EBAu, (uintptr_t)&cf_lv1_show_msg);
    }

    /*
     * [MV1] + [MV2] Fix player_move_or_charge (0x0044465B):
     * - [MV1] @ 0x00444B9E: OOB target_hex read after clear-flags loop clobbers [ebp-0x14],
     *   plus elem0_dest_hex ([ebp-0xB4]) fallback when (0,0) has no living element.
     * - [MV2] @ 0x00444AE8: g_charge_target_uid (0x4F9ED4) only checked anchor_hex instead of
     *   all living elements of the charging formation, silently cancelling flank/wide charges.
     */
    if (GetPrivateProfileIntA("Fehlerbehebungen", "BewegungTargetHexBugBeheben", 1, ini_path) != 0) {
        static const uint8_t mv1_exp[6] = { 0x8B, 0x45, 0xEC, 0x8D, 0x04, 0x80 };
        cf_install_jmp(0x00444B9Eu, mv1_exp, sizeof(mv1_exp), (uintptr_t)&cf_mv1_target_hex_hook);

        static const uint8_t mv2_exp[9] = { 0x8B, 0x45, 0xEC, 0x8B, 0x0D, 0xD0, 0x87, 0x5F, 0x00 };
        cf_install_jmp(0x00444AE8u, mv2_exp, sizeof(mv2_exp), (uintptr_t)&cf_mv2_charge_target_hook);
    }
}
