/* SPDX-License-Identifier: EUPL-1.2 */
#include "debug.h"
#include <string.h>

enum { INV, INH, IM8, IM16, DIR, IDX, EXT, REL8, REL16, REGS, STKS, STKU };

/* lignes $00, $40, $50, $60, $70 : même ordre ; NULL : code inconnu */
static const char *const rmw[16] = {"NEG", 0, 0, "COM", "LSR", 0, "ROR", "ASR", "ASL", "ROL", "DEC", 0, "INC", "TST", "JMP", "CLR"};
static const char *const alu[2][16] = {
    {"SUBA", "CMPA", "SBCA", "SUBD", "ANDA", "BITA", "LDA", "STA", "EORA", "ADCA", "ORA", "ADDA", "CMPX", "JSR", "LDX", "STX"},
    {"SUBB", "CMPB", "SBCB", "ADDD", "ANDB", "BITB", "LDB", "STB", "EORB", "ADCB", "ORB", "ADDB", "LDD", "STD", "LDU", "STU"}};
static const char *const cond[16] = {"BRA", "BRN", "BHI", "BLS", "BCC", "BCS", "BNE", "BEQ", "BVC", "BVS", "BPL", "BMI", "BGE", "BLT", "BGT", "BLE"};
static const char *const regs[16] = {"D", "X", "Y", "U", "S", "PC", 0, 0, "A", "B", "CC", "DP", 0, 0, 0, 0};

typedef struct { peek_fn peek; const void *ud; uint16_t pc; } reader_t;
static uint8_t next(reader_t *r) { return r->peek(r->ud, r->pc++); }
static uint16_t next16(reader_t *r) { uint8_t h = next(r); return (uint16_t)(h << 8 | next(r)); }

static const char *decode(uint8_t page, uint8_t op, int *mode)
{
    static const uint8_t am[4] = {IM8, DIR, IDX, EXT};
    int hi = op >> 4, lo = op & 15;
    *mode = INH;
    if (page) {
        if (hi == 2 && page == 0x10 && lo) { *mode = REL16; return cond[lo]; }
        if (op == 0x3F) return page == 0x10 ? "SWI2" : "SWI3";
        if (op < 0x80) return NULL;
        int a = hi & 3;
        const char *t = NULL;
        *mode = a ? am[a] : IM16;
        if (op & 0x40) {
            if (page == 0x10 && lo == 14) t = "LDS";
            if (page == 0x10 && lo == 15 && a) t = "STS";
        } else {
            if (lo == 3) t = page == 0x10 ? "CMPD" : "CMPU";
            if (lo == 12) t = page == 0x10 ? "CMPY" : "CMPS";
            if (page == 0x10 && lo == 14) t = "LDY";
            if (page == 0x10 && lo == 15 && a) t = "STY";
        }
        return t;
    }
    if (op >= 0x80) {
        int a = hi & 3;
        bool second = op & 0x40;
        *mode = am[a];
        if (!a) {
            if (op == 0x8D) { *mode = REL8; return "BSR"; }
            if (lo == 7 || lo == 15 || lo == 13) return NULL;
            if (lo == 3 || lo == 12 || lo == 14) *mode = IM16;
        }
        return alu[second][lo];
    }
    switch (hi) {
    case 0: *mode = DIR; return rmw[lo];
    case 4: case 5: return lo == 14 ? NULL : rmw[lo];
    case 6: *mode = IDX; return rmw[lo];
    case 7: *mode = EXT; return rmw[lo];
    case 2: *mode = REL8; return cond[lo];
    default: break;
    }
    switch (op) {
    case 0x12: return "NOP";
    case 0x13: return "SYNC";
    case 0x16: *mode = REL16; return "LBRA";
    case 0x17: *mode = REL16; return "LBSR";
    case 0x19: return "DAA";
    case 0x1A: *mode = IM8; return "ORCC";
    case 0x1C: *mode = IM8; return "ANDCC";
    case 0x1D: return "SEX";
    case 0x1E: *mode = REGS; return "EXG";
    case 0x1F: *mode = REGS; return "TFR";
    case 0x30: *mode = IDX; return "LEAX";
    case 0x31: *mode = IDX; return "LEAY";
    case 0x32: *mode = IDX; return "LEAS";
    case 0x33: *mode = IDX; return "LEAU";
    case 0x34: *mode = STKS; return "PSHS";
    case 0x35: *mode = STKS; return "PULS";
    case 0x36: *mode = STKU; return "PSHU";
    case 0x37: *mode = STKU; return "PULU";
    case 0x39: return "RTS";
    case 0x3A: return "ABX";
    case 0x3B: return "RTI";
    case 0x3C: *mode = IM8; return "CWAI";
    case 0x3D: return "MUL";
    case 0x3F: return "SWI";
    default: return NULL;
    }
}

static bool indexed(reader_t *r, char *o, size_t n)
{
    uint8_t p = next(r);
    char reg = "XYUS"[p >> 5 & 3], t[32];
    if (!(p & 0x80)) {
        int v = (p & 15) - (p & 16);
        snprintf(o, n, "%s$%X,%c", v < 0 ? "-" : "", v < 0 ? -v : v, reg);
        return true;
    }
    bool ind = p & 0x10;
    int v;
    switch (p & 15) {
    case 0: if (ind) return false; snprintf(t, sizeof t, ",%c+", reg); break;
    case 1: snprintf(t, sizeof t, ",%c++", reg); break;
    case 2: if (ind) return false; snprintf(t, sizeof t, ",-%c", reg); break;
    case 3: snprintf(t, sizeof t, ",--%c", reg); break;
    case 4: snprintf(t, sizeof t, ",%c", reg); break;
    case 5: snprintf(t, sizeof t, "B,%c", reg); break;
    case 6: snprintf(t, sizeof t, "A,%c", reg); break;
    case 8: v = (int8_t)next(r); snprintf(t, sizeof t, "%s$%02X,%c", v < 0 ? "-" : "", v < 0 ? -v : v, reg); break;
    case 9: v = (int16_t)next16(r); snprintf(t, sizeof t, "%s$%04X,%c", v < 0 ? "-" : "", v < 0 ? -v : v, reg); break;
    case 11: snprintf(t, sizeof t, "D,%c", reg); break;
    case 12: v = (int8_t)next(r); snprintf(t, sizeof t, "$%04X,PCR", (uint16_t)(r->pc + v)); break;
    case 13: v = (int16_t)next16(r); snprintf(t, sizeof t, "$%04X,PCR", (uint16_t)(r->pc + v)); break;
    case 15: if (!ind) return false; snprintf(t, sizeof t, "$%04X", next16(r)); break;
    default: return false;
    }
    snprintf(o, n, ind ? "[%s]" : "%s", t);
    return true;
}

int disasm6809(peek_fn peek, const void *ud, uint16_t pc, char out[64])
{
    reader_t r = {peek, ud, pc};
    uint8_t op = next(&r), page = 0;
    int mode;
    char arg[40] = "";
    if (op == 0x10 || op == 0x11) { page = op; op = next(&r); }
    const char *name = decode(page, op, &mode);
    bool ok = name != NULL;
    if (ok) switch (mode) {
        case IM8: snprintf(arg, sizeof arg, "#$%02X", next(&r)); break;
        case IM16: snprintf(arg, sizeof arg, "#$%04X", next16(&r)); break;
        case DIR: snprintf(arg, sizeof arg, "<$%02X", next(&r)); break;
        case EXT: snprintf(arg, sizeof arg, "$%04X", next16(&r)); break;
        case IDX: ok = indexed(&r, arg, sizeof arg); break;
        case REL8: { int v = (int8_t)next(&r); snprintf(arg, sizeof arg, "$%04X", (uint16_t)(r.pc + v)); break; }
        case REL16: { uint16_t v = next16(&r); snprintf(arg, sizeof arg, "$%04X", (uint16_t)(r.pc + v)); break; }
        case REGS: {
            uint8_t v = next(&r);
            ok = regs[v >> 4] && regs[v & 15];
            if (ok) snprintf(arg, sizeof arg, "%s,%s", regs[v >> 4], regs[v & 15]);
            break;
        }
        case STKS: case STKU: {
            static const char *const t[8] = {"CC", "A", "B", "DP", "X", "Y", "U", "PC"};
            uint8_t v = next(&r);
            for (int i = 0; i < 8; i++) if (v >> i & 1) {
                if (*arg) strcat(arg, ",");
                strcat(arg, i == 6 && mode == STKU ? "S" : t[i]);
            }
            break;
        }
        default: break;
    }
    if (!ok) { snprintf(out, 64, "FCB   $%02X", peek(ud, pc)); return 1; }
    char full[8];
    snprintf(full, sizeof full, "%s%s%s", page == 0x10 && mode == REL16 ? "L" : "", name, !page && op >> 4 == 4 ? "A" : !page && op >> 4 == 5 ? "B" : "");
    snprintf(out, 64, *arg ? "%-5s %s" : "%s", full, arg);
    return (uint16_t)(r.pc - pc);
}
