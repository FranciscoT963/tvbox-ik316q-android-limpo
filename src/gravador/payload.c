/* GRAVADOR limitado aos setores do Android (ate o fim da super) e inicio do UDISK; derivado do leitor.
 * Leitor SOMENTE LEITURA do eMMC (SMHC2) para Allwinner H616 em modo FEL.
 * Unico comando de escrita: CMD25 abaixo de LIMIT. Nunca CMD6/24/35/36/38/42. */
#include <stdint.h>
typedef volatile uint32_t vu32;
#define R(a) (*(vu32 *)(a))
#define CCU 0x03001000u
#define PIO 0x0300b000u
#define MMC 0x04022000u
#define GCTRL R(MMC+0x00)
#define CLKCR R(MMC+0x04)
#define TMOUT R(MMC+0x08)
#define WIDTH R(MMC+0x0c)
#define BLKSZ R(MMC+0x10)
#define BYTES R(MMC+0x14)
#define CMD   R(MMC+0x18)
#define ARG   R(MMC+0x1c)
#define RESP(n) R(MMC+0x20+4*(n))
#define IMASK R(MMC+0x30)
#define RINT  R(MMC+0x38)
#define STAT  R(MMC+0x3c)
#define HWRST R(MMC+0x78)
#define THLDC R(MMC+0x100)
#define SAMP  R(MMC+0x144)
#define FIFO  R(MMC+0x200)
#define BUF ((uint32_t *)0x30000)
#define MAXSEC 256u
#define ERRBITS 0xbbc2u   /* erros do RINT, sem o bit 10 (troca de tensao) */
#define POLL 2000000u

#define LIMIT 4431872u /* fim da super */
#define UD 6615040u    /* UDISK: so os primeiros 4 MiB */
#define LONGPOLL 30000000u
struct st { vu32 op, lba, count, err, step, rint, stat, ocr, cid[4], csd[4], r1, sctlr, sum, map, fill[32]; };
#define S ((struct st *)0x2b000)

#include "unpack.h"
static void delay(uint32_t n) { while (n--) (void)STAT; }

static int upclk(void)
{
	uint32_t n = POLL;
	CMD = (1u<<31) | (1u<<21) | (1u<<13);
	while (CMD & (1u<<31)) if (!--n) return 1;
	RINT = RINT;
	return 0;
}
static int setclk(uint32_t mod)
{
	CLKCR = 0;
	if (upclk()) return 1;
	R(CCU+0x838) = (1u<<31) | mod;       /* fonte OSC24M */
	SAMP = 1u<<7;
	CLKCR = 1u<<16;
	return upclk();
}
/* resp: 0 nenhuma, 1 curta+crc, 2 longa+crc, 3 curta sem crc */
static int cmd(uint32_t idx, uint32_t arg, int resp, uint32_t blocks)
{
	uint32_t v = 1u<<31, n, i, words;
	switch (idx) {                       /* LISTA FECHADA: so leitura */
	case 0: if (arg) return 90; break;
	case 1: case 2: case 3: case 7: case 9: case 13: break;
	case 8: if (blocks != 1) return 91; break;
	case 18: if (blocks < 2 || blocks > MAXSEC) return 92; break;
	case 25: if (blocks < 2 || blocks > MAXSEC || !((arg < LIMIT && blocks <= LIMIT - arg) || (arg >= UD && arg < UD + 8192 && blocks <= UD + 8192 - arg))) return 93; break;
	default: return 99;
	}
	S->step = idx;
	n = POLL; while (CMD & (1u<<31)) if (!--n) return 1;
	RINT = 0xffffffff;
	if (!idx) v |= 1u<<15;
	if (resp) v |= 1u<<6;
	if (resp == 2) v |= 1u<<7;
	if (resp == 1 || resp == 2) v |= 1u<<8;
	if (blocks) {
		v |= (1u<<9) | (1u<<13);
		if (idx == 25) v |= 1u<<10;  /* escrita */
		if (blocks > 1) v |= 1u<<12; /* CMD12 automatico */
		BLKSZ = 512; BYTES = blocks * 512;
		GCTRL |= 1u<<31;
	}
	ARG = arg;
	CMD = v | idx;
	words = blocks * 128; n = POLL;
	if (idx == 25) {
		n = LONGPOLL;
		for (i = 0; i < words; ) {
			if (STAT & 8) { if ((RINT & ERRBITS) || !--n) goto bad; continue; }
			FIFO = BUF[i++];
		}
	} else for (i = 0; i < words; ) {
		uint32_t s = STAT, l;
		if (s & 4) {
			if ((RINT & ERRBITS) || !--n) goto bad;
			continue;
		}
		l = (s >> 17) & 0x3fff;
		if (!l && (s & 8)) l = 32;
		if (l > words - i) l = words - i;
		while (l--) BUF[i++] = FIFO;
		n = POLL;
	}
	n = POLL; while (!(RINT & 4)) if ((RINT & ERRBITS) || !--n) goto bad;
	if (blocks) {
		uint32_t done = blocks > 1 ? 1u<<14 : 1u<<3;
		n = LONGPOLL; while (!(RINT & done)) if ((RINT & ERRBITS) || !--n) goto bad;
		if (RINT & ERRBITS) goto bad;
	}
	if (idx == 7 || idx == 25) { n = LONGPOLL; while (STAT & (1u<<9)) if (!--n) goto bad; }
	S->r1 = RESP(0);
	RINT = 0xffffffff;
	if (blocks) { GCTRL |= 2; n = POLL; while (GCTRL & 2) if (!--n) return 3; }
	return 0;
bad:
	S->rint = RINT; S->stat = STAT;
	GCTRL = 7; delay(20000); upclk(); RINT = 0xffffffff;
	return 2;
}
static int init(void)
{
	uint32_t p, i;
	for (p = 0; p <= 16; p++) {          /* PC0-1,5-6,8-11,13-16 = SDC2 */
		if ((p > 1 && p < 5) || p == 7 || p == 12) continue;
		vu32 *c = (vu32 *)(PIO + 0x48 + (p / 8) * 4);
		vu32 *d = (vu32 *)(PIO + 0x48 + 0x10 + (p / 16) * 4);
		vu32 *u = (vu32 *)(PIO + 0x48 + 0x1c + (p / 16) * 4);
		(void)d;
		*u = (*u & ~(3u << (p % 16 * 2))) | (1u << (p % 16 * 2));
		*c = (*c & ~(15u << (p % 8 * 4))) | (3u << (p % 8 * 4));
	}
	R(CCU+0x84c) |= 1u<<18;
	R(CCU+0x838) = (1u<<31) | (3u<<8) | 15;
	R(CCU+0x84c) |= 1u<<2;
	delay(1000);
	GCTRL = 7; delay(20000);
	HWRST = 1;
	THLDC = (512u<<16) | 5;
	IMASK = 0; TMOUT = 0xffffff40; WIDTH = 0;
	if (setclk((3u<<8) | 15)) return 10; /* ~187 kHz */
	delay(100000);
	if (cmd(0, 0, 0, 0)) return 11;
	delay(20000);
	for (i = 0; ; i++) {
		if (cmd(1, 0x40ff8080, 3, 0)) return 12;
		S->ocr = S->r1;
		if (S->ocr & (1u<<31)) break;
		if (i > 1500) return 13;
		delay(2000);
	}
	if (cmd(2, 0, 2, 0)) return 14;
	for (i = 0; i < 4; i++) S->cid[i] = RESP(3 - i);
	if (cmd(3, 1u<<16, 1, 0)) return 15;
	if (cmd(9, 1u<<16, 2, 0)) return 16;
	for (i = 0; i < 4; i++) S->csd[i] = RESP(3 - i);
	if (cmd(7, 1u<<16, 1, 0)) return 17;
	if (setclk(0)) return 18;            /* 24 MHz, 1 bit: modo padrao */
	if (cmd(8, 0, 1, 1)) return 19;      /* EXT_CSD -> BUF */
	return 0;
}
/* Soma de todo o bloco e compactacao: paginas de 4 KiB uniformes nao sao enviadas */
static void pack(uint32_t secs)
{
	uint32_t pages = secs / 8, p, i, sum = 0, map = 0, *out = BUF;
	for (p = 0; p < pages; p++) {
		uint32_t *in = BUF + p * 1024, first = in[0], diff = 0;
		for (i = 0; i < 1024; i++) {
			uint32_t w = in[i];
			sum = ((sum << 1) | (sum >> 31)) + w;
			diff |= w ^ first;
		}
		S->fill[p] = first;
		if (diff) {
			map |= 1u << p;
			if (out != in) for (i = 0; i < 1024; i++) out[i] = in[i];
			out += 1024;
		}
	}
	S->sum = sum; S->map = map;
}
__attribute__((section(".start"))) void start(void)
{
	uint32_t sc;
	__asm__ volatile("mrc p15,0,%0,c1,c0,0":"=r"(sc));
	__asm__ volatile("mcr p15,0,%0,c7,c5,0\n dsb sy\n isb"::"r"(0));
	S->rint = S->stat = 0;
	if (S->op == 3) {                    /* fim: volta o cache ao estado original */
		sc = S->sctlr;
		S->err = 0;
	} else {
		if (S->op == 1 && S->sctlr == 0xffffffff) S->sctlr = sc;
		sc |= 1u << 12;
		__asm__ volatile("mcr p15,0,%0,c1,c0,0\n isb"::"r"(sc));
		if (S->op == 1) S->err = init();
		else if (S->op == 2) {
			S->err = (S->count & 7) ? 97 : cmd(18, S->lba, 1, S->count);
			if (!S->err) pack(S->count);
		} else if (S->op == 4) {
			uint32_t c = S->count, k;
			if ((c & 7) || !c || c > MAXSEC) S->err = 97;
			else if (unpack(BUF, c / 8, S->map, S->fill) != S->sum) S->err = 95; /* USB corrompeu: nao grava */
			else if (!(S->err = cmd(25, S->lba, 1, c))) {
				if (S->r1 & 0xfdffe008u) S->err = 94;
				for (k = 0; !S->err; k++) {
					if (cmd(13, 1u<<16, 1, 0)) S->err = 96;
					else if (S->r1 & 0xfdffe008u) S->err = 94;
					else if ((S->r1 & 0x1f00) == 0x900) break; /* pronto, estado tran */
					else if (k > 200000) S->err = 96;
				}
			}
		} else S->err = 98;
	}
	__asm__ volatile("dsb sy\n mcr p15,0,%0,c1,c0,0\n mcr p15,0,%1,c7,c5,0\n dsb sy\n isb"::"r"(sc),"r"(0));
}
