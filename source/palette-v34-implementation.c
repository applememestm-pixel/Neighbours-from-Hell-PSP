/* Exact insertion-order palette mapping with a bounded 512-slot index.
 * Empty slot is zero; palette index N is stored as N+1.
 * Overflow still maps unrepresentable colors to index 0 as in v33. */
static int _get_or_add_palette_color(g2dColor color, g2dColor *palette, int *pal_count, int max_colors, u16 index[512]) {
    unsigned int hash = (unsigned int)color;
    hash ^= hash >> 16; hash *= 0x7feb352du; hash ^= hash >> 15;
    unsigned int slot = hash & 511u;
    for (unsigned int probes=0; probes<512; ++probes,slot=(slot+1u)&511u) {
        int entry=index[slot];
        if (entry) {
            if (palette[entry-1]==color) return entry-1;
            continue;
        }
        if (*pal_count>=max_colors) return 0;
        int result=*pal_count;
        palette[result]=color; index[slot]=(u16)(result+1); ++*pal_count;
        return result;
    }
    return 0;
}
