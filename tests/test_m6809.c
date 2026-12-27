/* SPDX-License-Identifier: EUPL-1.2 */
#include "check.h"
#include "m6809.h"
#include <string.h>

static uint8_t mem[65536];
static uint8_t rd(void *u, uint16_t a) { (void)u; return mem[a]; }
static void wr(void *u, uint16_t a, uint8_t v) { (void)u; mem[a] = v; }
static m6809_t c;

/* place le code en $1000 ; X = $2000, Y = $3000, U = $4000, S = $5000 */
static int run(const uint8_t *code, size_t n, uint8_t a, uint8_t b, uint8_t cc)
{
    memset(mem, 0, sizeof mem);
    memcpy(mem + 0x1000, code, n);
    c = (m6809_t){.rd = rd, .wr = wr, .pc = 0x1000, .x = 0x2000, .y = 0x3000, .u = 0x4000, .s = 0x5000, .a = a, .b = b, .cc = cc};
    return m6809_step(&c);
}
#define RUN(a, b, cc, ...) run((const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}), a, b, cc)

int main(void)
{
    /* arithmétique et indicateurs */
    CHECK_EQ(RUN(0x7F, 0, 0, 0x8B, 0x01), 2); CHECK_EQ(c.a, 0x80); CHECK_EQ(c.cc, CC_N | CC_V | CC_H);
    RUN(0xFF, 0, 0, 0x8B, 0x01); CHECK_EQ(c.a, 0); CHECK_EQ(c.cc, CC_Z | CC_C | CC_H);
    RUN(0x10, 0, CC_C, 0x89, 0x0F); CHECK_EQ(c.a, 0x20); CHECK(c.cc & CC_H);
    RUN(0x80, 0, 0, 0x80, 0x01); CHECK_EQ(c.a, 0x7F); CHECK_EQ(c.cc, CC_V);
    RUN(0x00, 0, 0, 0x81, 0x01); CHECK_EQ(c.a, 0); CHECK_EQ(c.cc, CC_N | CC_C);
    RUN(0x80, 0, 0, 0x40); CHECK_EQ(c.a, 0x80); CHECK_EQ(c.cc, CC_N | CC_V | CC_C);
    RUN(0x55, 0, CC_V, 0x43); CHECK_EQ(c.a, 0xAA); CHECK_EQ(c.cc, CC_N | CC_C);
    RUN(0x81, 0, 0, 0x46); CHECK_EQ(c.a, 0x40); CHECK_EQ(c.cc, CC_C);
    RUN(0x40, 0, CC_C, 0x49); CHECK_EQ(c.a, 0x81); CHECK_EQ(c.cc, CC_N | CC_V);
    RUN(0x7F, 0, CC_C, 0x4C); CHECK_EQ(c.a, 0x80); CHECK_EQ(c.cc, CC_N | CC_V | CC_C);
    CHECK_EQ(RUN(0x0C, 0x64, 0, 0x3D), 11); CHECK_EQ(c.a << 8 | c.b, 0x04B0); CHECK(c.cc & CC_C);
    RUN(0x3C, 0, 0, 0x19); CHECK_EQ(c.a, 0x42);
    RUN(0x9A, 0, 0, 0x19); CHECK_EQ(c.a, 0); CHECK(c.cc & CC_C);
    RUN(0, 0x80, 0, 0x1D); CHECK_EQ(c.a, 0xFF); CHECK(c.cc & CC_N);
    CHECK_EQ(RUN(0x12, 0x34, 0, 0xC3, 0x11, 0x11), 4); CHECK_EQ(c.a << 8 | c.b, 0x2345);
    CHECK_EQ(RUN(0x80, 0x00, 0, 0x83, 0x00, 0x01), 4); CHECK_EQ(c.a << 8 | c.b, 0x7FFF); CHECK_EQ(c.cc, CC_V);
    CHECK_EQ(RUN(0x12, 0x34, 0, 0x10, 0x83, 0x12, 0x34), 5); CHECK_EQ(c.cc, CC_Z); CHECK_EQ(c.a, 0x12);
    CHECK_EQ(RUN(0, 0, 0, 0x11, 0x8C, 0x50, 0x00), 5); CHECK_EQ(c.cc, CC_Z);
    CHECK_EQ(RUN(0, 0, 0, 0x11, 0x83, 0x40, 0x01), 5); CHECK_EQ(c.cc, CC_N | CC_C);
    /* chargements, rangements */
    CHECK_EQ(RUN(0, 0, 0, 0x8E, 0x12, 0x34), 3); CHECK_EQ(c.x, 0x1234);
    CHECK_EQ(RUN(0, 0, 0, 0x10, 0xCE, 0x12, 0x34), 4); CHECK_EQ(c.s, 0x1234); CHECK(c.nmi_armed);
    CHECK_EQ(RUN(0xAB, 0xCD, 0, 0xFD, 0x60, 0x00), 6); CHECK_EQ(mem[0x6000] << 8 | mem[0x6001], 0xABCD);
    CHECK_EQ(RUN(0, 0, 0, 0x10, 0xBF, 0x60, 0x00), 7); CHECK_EQ(mem[0x6000], 0x30);
    CHECK_EQ(RUN(0, 0, 0, 0x7F, 0x10, 0x00), 7); CHECK_EQ(mem[0x1000], 0); CHECK_EQ(c.cc, CC_Z);
    /* modes indexés */
    CHECK_EQ(RUN(0, 0, 0, 0x30, 0x1F), 5); CHECK_EQ(c.x, 0x1FFF);
    CHECK_EQ(RUN(0, 0, 0, 0x30, 0x88, 0x80), 5); CHECK_EQ(c.x, 0x1F80);
    CHECK_EQ(RUN(0, 0, 0, 0x30, 0x89, 0x01, 0x00), 8); CHECK_EQ(c.x, 0x2100);
    CHECK_EQ(RUN(0, 0, 0, 0x30, 0x8D, 0x00, 0x10), 9); CHECK_EQ(c.x, 0x1014);
    CHECK_EQ(RUN(0, 0, 0, 0x30, 0x8C, 0xFD), 5); CHECK_EQ(c.x, 0x1000);
    CHECK_EQ(RUN(0x01, 0x02, 0, 0x30, 0x8B), 8); CHECK_EQ(c.x, 0x2102);
    CHECK_EQ(RUN(0, 0xFF, 0, 0x30, 0xA5), 5); CHECK_EQ(c.x, 0x2FFF);
    CHECK_EQ(RUN(0x5A, 0, 0, 0xA7, 0x80), 6); CHECK_EQ(mem[0x2000], 0x5A); CHECK_EQ(c.x, 0x2001);
    CHECK_EQ(RUN(0x5A, 0, 0, 0xA7, 0xC2), 6); CHECK_EQ(mem[0x3FFF], 0x5A);
    CHECK_EQ(RUN(0, 0, 0, 0xEC, 0x81), 8); CHECK_EQ(c.x, 0x2002);
    CHECK_EQ(RUN(0, 0, 0, 0x6E, 0x9F, 0x10, 0x01), 8); CHECK_EQ(c.pc, 0x9F10);
    /* branchements et sous-programmes */
    CHECK_EQ(RUN(0, 0, 0, 0x20, 0xFE), 3); CHECK_EQ(c.pc, 0x1000);
    CHECK_EQ(RUN(0, 0, CC_Z, 0x10, 0x27, 0x01, 0x00), 6); CHECK_EQ(c.pc, 0x1104);
    CHECK_EQ(RUN(0, 0, 0, 0x10, 0x27, 0x01, 0x00), 5); CHECK_EQ(c.pc, 0x1004);
    RUN(0, 0, CC_N, 0x2D, 0x10); CHECK_EQ(c.pc, 0x1012);
    RUN(0, 0, CC_N | CC_V, 0x2E, 0x10); CHECK_EQ(c.pc, 0x1012);
    RUN(0, 0, CC_C, 0x22, 0x10); CHECK_EQ(c.pc, 0x1002);
    CHECK_EQ(RUN(0, 0, 0, 0x8D, 0x10), 7); CHECK_EQ(c.pc, 0x1012); CHECK_EQ(mem[0x4FFF], 0x02);
    CHECK_EQ(RUN(0, 0, 0, 0xBD, 0x12, 0x34), 8); CHECK_EQ(c.pc, 0x1234); CHECK_EQ(mem[0x4FFF], 0x03);
    /* piles : ordre CC A B DP X Y U PC */
    CHECK_EQ(RUN(0x11, 0x22, 0, 0x34, 0xFF, 0x35, 0xFF), 17); CHECK_EQ(c.s, 0x4FF4);
    CHECK_EQ(mem[0x4FF5], 0x11); CHECK_EQ(mem[0x4FF6], 0x22); CHECK_EQ(mem[0x4FF8], 0x20); CHECK_EQ(mem[0x4FFC], 0x40);
    c.a = c.b = 0; c.x = c.y = c.u = 0;
    CHECK_EQ(m6809_step(&c), 17); CHECK_EQ(c.a, 0x11); CHECK_EQ(c.x, 0x2000); CHECK_EQ(c.u, 0x4000); CHECK_EQ(c.pc, 0x1002);
    CHECK_EQ(RUN(0x12, 0x34, 0, 0x1E, 0x01), 8); CHECK_EQ(c.x, 0x1234); CHECK_EQ(c.a, 0x20);
    CHECK_EQ(RUN(0x77, 0, 0, 0x1F, 0x8B), 6); CHECK_EQ(c.dp, 0x77);
    /* interruptions */
    RUN(0, 0, 0, 0x12, 0x12); mem[0xFFF8] = 0x20; mem[0x2000] = 0x3B; c.irq = true;
    CHECK_EQ(m6809_step(&c), 19); CHECK_EQ(c.pc, 0x2000); CHECK(c.cc & CC_I); CHECK_EQ(c.s, 0x4FF4);
    c.irq = false; CHECK_EQ(m6809_step(&c), 15); CHECK_EQ(c.pc, 0x1001); CHECK_EQ(c.s, 0x5000);
    RUN(0, 0, 0, 0x12, 0x12); mem[0xFFF6] = 0x20; mem[0x2000] = 0x3B; c.firq = true;
    CHECK_EQ(m6809_step(&c), 10); CHECK_EQ(c.s, 0x4FFD); c.firq = false; CHECK_EQ(m6809_step(&c), 6); CHECK_EQ(c.pc, 0x1001);
    RUN(0, 0, CC_I, 0x12, 0x12); c.irq = true; m6809_step(&c); CHECK_EQ(c.pc, 0x1002);
    RUN(0, 0, CC_I, 0x13, 0x12); CHECK_EQ(m6809_step(&c), 1); c.irq = true; m6809_step(&c); CHECK_EQ(c.pc, 0x1002);
    CHECK_EQ(RUN(0, 0, CC_I, 0x3C, 0xEF), 20); mem[0xFFF8] = 0x20; m6809_step(&c); CHECK_EQ(c.pc, 0x1002);
    c.irq = true; m6809_step(&c); CHECK_EQ(c.pc, 0x2000); CHECK_EQ(c.s, 0x4FF4);
    CHECK_EQ(RUN(0, 0, 0, 0x3F), 19); CHECK_EQ(c.cc, CC_E | CC_I | CC_F);
    CHECK_EQ(RUN(0, 0, 0, 0x10, 0x3F), 20); CHECK_EQ(c.cc, CC_E);
    RUN(0, 0, 0, 0x87); CHECK_EQ(c.illegal, 1);
    return done("6809");
}
