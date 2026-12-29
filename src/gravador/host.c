#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <io.h>
#include <fcntl.h>
#include <stddef.h>
#include "fel_lib.h"
#include "payload.h"
#include "unpack.h"
#define CODE 0x2a000
#define ST   0x2b000
#define BUF  0x30000
#define CH   256u
#define LIMIT 4431872u
#define UD 6615040u
struct st { uint32_t op, lba, count, err, step, rint, stat, ocr, cid[4], csd[4], r1, sctlr, sum, map, fill[32]; } s;
static feldev_handle *d; static int fd; static uint64_t usb;
static uint32_t sumof(const uint32_t *w, uint32_t n) { uint32_t x = 0; while (n--) x = (x << 1 | x >> 31) + *w++; return x; }
static int go(void)
{
	aw_fel_execute(d, CODE); aw_fel_read(d, ST, &s, sizeof s);
	if (s.err) fprintf(stderr, "op %u lba %u: err %u cmd %u rint %08x stat %08x r1 %08x\n", s.op, s.lba, s.err, s.step, s.rint, s.stat, s.r1);
	return s.err;
}
static int run(uint32_t op, uint32_t lba, uint32_t n) { uint32_t p[3] = { op, lba, n }; aw_fel_write(d, p, ST, sizeof p); return go(); }
static void load(uint32_t lba, uint32_t *b) { if (lba >= UD) { memset(b, 0, CH*512); return; } _lseeki64(fd, (int64_t)lba * 512, SEEK_SET); if (_read(fd, b, CH*512) != (int)(CH*512)) { fprintf(stderr, "leitura da imagem falhou\n"); exit(1); } }
static uint32_t pack(const uint32_t *b, uint32_t *o, struct st *t)
{
	uint32_t k = 0; t->map = 0; t->sum = sumof(b, CH*128);
	for (uint32_t p = 0; p < CH/8; p++) { const uint32_t *w = b + p*1024; int u = 1; t->fill[p] = w[0];
		for (int i = 1; i < 1024; i++) if (w[i] != w[0]) { u = 0; break; }
		if (!u) { t->map |= 1u << p; memcpy(o + 1024*k++, w, 4096); } }
	return k;
}
static uint32_t b[CH*128], o[CH*128];
static int put(uint32_t lba)
{
	struct st t; load(lba, b); uint32_t k = pack(b, o, &t);
	for (int a = 0; a < 4; a++) {
		if (k) aw_fel_write(d, o, BUF, k*4096);
		usb += k*4096; t.op = 4; t.lba = lba; t.count = CH;
		aw_fel_write(d, &t, ST, 12); aw_fel_write(d, &t.sum, ST + offsetof(struct st, sum), sizeof t - offsetof(struct st, sum));
		if (!go()) return 0;
		if (run(1, 0, 0)) return 1;
	}
	return 1;
}
static int check(uint32_t lba) { load(lba, b); uint32_t w = sumof(b, CH*128); for (int a = 0; a < 3; a++) { if (!run(2, lba, CH)) return s.sum != w; if (run(1, 0, 0)) return 2; } return 2; }
static double now(void){ struct timespec t; timespec_get(&t, TIME_UTC); return t.tv_sec + t.tv_nsec/1e9; }
int main(int c, char **v)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (c < 3) return 1;
	fd = _open(v[2], _O_BINARY | _O_RDONLY); if (fd < 0 || _lseeki64(fd, 0, SEEK_END) != (int64_t)LIMIT*512) { fprintf(stderr, "imagem errada\n"); return 1; }
	static uint32_t Q[20000]; uint32_t N = 0; FILE *lf = c > 3 ? fopen(v[3], "r") : 0; if (!lf) return 1;
	while (N < 20000 && fscanf(lf, "%u", &Q[N]) == 1) { if (!(Q[N] < LIMIT/CH || (Q[N] >= UD/CH && Q[N] < UD/CH + 32))) { fprintf(stderr, "bloco proibido\n"); return 1; } N++; }
	double t0 = now(), tl = t0;
	if (!strcmp(v[1], "simular")) { /* sem placa: empacota, desempacota e compara tudo */
		uint64_t k = 0; struct st t;
		for (uint32_t i = 0; i < N; i++) { load(Q[i]*CH, b); uint32_t q = pack(b, o, &t); k += q; memset(o + q*1024, 0xa5, (CH/8 - q)*4096);
			if (unpack(o, CH/8, t.map, t.fill) != t.sum || memcmp(o, b, sizeof b)) { printf("FALHA no bloco %u\n", i); return 1; } }
		printf("simulacao OK: %u blocos %.0f MB a enviar de %.0f\n", N, k*4096/1e6, N*131072.0/1e6); return 0;
	}
	int wr = !strcmp(v[1], "gravar"), ck = !strcmp(v[1], "conferir"); if (!wr && !ck) return 1;
	uint32_t from = c > 4 ? strtoul(v[4], 0, 0) : 0;
	d = feldev_open(-1, -1, AW_USB_VENDOR_ID, AW_USB_PRODUCT_ID);
	if (d->soc_version.soc_id != 0x1823) { fprintf(stderr, "chip inesperado\n"); return 1; }
	aw_fel_write(d, payload, CODE, sizeof payload); uint32_t ff = ~0u; aw_fel_write(d, &ff, ST + offsetof(struct st, sctlr), 4);
	if (run(1, 0, 0)) return 2;
	static uint8_t e[512]; aw_fel_read(d, BUF, e, 512); uint32_t secs = e[212] | e[213]<<8 | e[214]<<16 | (uint32_t)e[215]<<24;
	if (secs != 14942208 || (s.cid[0] >> 24) != 0x70) { fprintf(stderr, "eMCP diferente do copiado (%u)\n", secs); return 1; }
	uint32_t bad = 0;
	if (wr) {
		if (from == 0) { if (put(Q[N/2]*CH) || check(Q[N/2]*CH)) { fprintf(stderr, "teste de gravacao falhou; parei\n"); run(3,0,0); return 3; } printf("teste de um bloco OK\n"); t0 = now(); }
		for (uint32_t i = from; i < N; i++) {
			if (put(Q[i] * CH)) { fprintf(stderr, "falha no bloco %u\n", i); return 3; }
			double t = now(); if (t - tl > 15 || i == N-1) { printf("gravando %u/%u %.1f%% faltam %.0f min\n", i+1, N, 100.0*(i+1)/N, (t-t0)/(i-from+1)*(N-i-1)/60); tl = t; }
			if (_access("PARAR", 0) == 0) { printf("parada limpa; continuar em %u\n", i+1); run(3,0,0); return 5; }
		}
	} else {
		for (uint32_t i = 0; i < N; i++) { int r = check(Q[i]*CH); if (r) { bad++; printf("bloco %u difere (%d)\n", Q[i], r); if (bad > 50) break; }
			double t = now(); if (t - tl > 15 || i == N-1) { printf("conferindo %u/%u %.1f%% faltam %.0f min, diferentes %u\n", i+1, N, 100.0*(i+1)/N, (t-t0)/(i+1)*(N-i-1)/60, bad); tl = t; } }
	}
	run(3, 0, 0); printf(bad ? "TERMINOU COM DIFERENCAS\n" : "TERMINOU OK\n"); return bad ? 4 : 0;
}
