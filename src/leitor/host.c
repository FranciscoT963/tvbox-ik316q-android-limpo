#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <io.h>
#include <stddef.h>
#include <fcntl.h>
#include "fel_lib.h"
#include "payload.h"
#define CODE 0x2a000
#define ST   0x2b000
#define BUF  0x30000
#define CH   256
struct st { uint32_t op, lba, count, err, step, rint, stat, ocr, cid[4], csd[4], r1, sctlr, sum, map, fill[32]; } s;
static feldev_handle *d;
static int run(uint32_t op, uint32_t lba, uint32_t n)
{
	uint32_t p[3] = { op, lba, n };
	aw_fel_write(d, p, ST, sizeof p);
	aw_fel_execute(d, CODE);
	aw_fel_read(d, ST, &s, sizeof s);
	if (s.err) fprintf(stderr, "op %u lba %u: err %u cmd %u rint %08x stat %08x r1 %08x\n",
		op, lba, s.err, s.step, s.rint, s.stat, s.r1);
	return s.err;
}
static uint64_t usb;
static void fim(void) { run(3, 0, 0); }
static int get(uint32_t lba, uint32_t n, uint8_t *o)
{
	static uint32_t t[CH*128]; uint32_t k = 0, sum = 0, *w = (uint32_t *)o;
	if (run(2, lba, n)) return 1;
	uint32_t c = __builtin_popcount(s.map);
	if (c) aw_fel_read(d, BUF, t, c * 4096);
	usb += c * 4096;
	for (uint32_t p = 0; p < n / 8; p++) {
		if (s.map >> p & 1) memcpy(w + p*1024, t + 1024 * k++, 4096);
		else for (int i = 0; i < 1024; i++) w[p*1024 + i] = s.fill[p];
	}
	for (uint32_t i = 0; i < n * 128; i++) sum = (sum << 1 | sum >> 31) + w[i];
	if (sum != s.sum) { fprintf(stderr, "soma difere no setor %u\n", lba); return 1; }
	return 0;
}
static double now(void){ struct timespec t; timespec_get(&t, TIME_UTC); return t.tv_sec + t.tv_nsec/1e9; }
int main(int argc, char **argv)
{
	static uint8_t e[512], b[CH*512];
	setvbuf(stdout, NULL, _IONBF, 0);
	d = feldev_open(-1, -1, AW_USB_VENDOR_ID, AW_USB_PRODUCT_ID);
	if (d->soc_version.soc_id != 0x1823) { fprintf(stderr, "chip inesperado\n"); return 1; }
	aw_fel_write(d, payload, CODE, sizeof payload);
	uint32_t ff = 0xffffffff; aw_fel_write(d, &ff, ST + offsetof(struct st, sctlr), 4);
	if (run(1, 0, 0)) return 2;
	aw_fel_read(d, BUF, e, 512);
	printf("SCTLR original %08x\n", s.sctlr);
	uint32_t secs = e[212] | e[213]<<8 | e[214]<<16 | (uint32_t)e[215]<<24;
	if (argc == 2) {
		char nm[7] = {0};
		for (int i = 0; i < 6; i++) { int bit = 103 - 8*i; nm[i] = s.cid[3 - bit/32] >> (bit%32 - 7); }
		printf("OCR %08x  fabricante 0x%02x  nome '%s'\n", s.ocr, s.cid[0]>>24, nm);
		printf("setores %u (%.2f GB)  rev EXT_CSD %u\n", secs, secs*512.0/1e9, e[192]);
		printf("boot0/boot1 %u KiB cada, RPMB %u KiB, PARTITION_CONFIG 0x%02x\n", e[226]*128, e[168]*128, e[179]);
		printf("particoes GP: %02x%02x%02x %02x%02x%02x %02x%02x%02x %02x%02x%02x\n",
			e[143],e[144],e[145],e[146],e[147],e[148],e[149],e[150],e[151],e[152],e[153],e[154]);
		printf("vida util A/B 0x%02x/0x%02x, pre-EOL 0x%02x\n", e[268], e[269], e[267]);
		FILE *f = fopen(argv[1], "wb"); fwrite(e, 1, 512, f); fclose(f); fim();
		return 0;
	}
	if (argc != 4 && argc != 5) { fprintf(stderr, "uso: emmc-ler extcsd.bin | emmc-ler lba qtd|all arquivo (continua se existir)\n"); return 1; }
	uint32_t lba = strtoul(argv[1], 0, 0), n = strcmp(argv[2], "all") ? strtoul(argv[2], 0, 0) : secs - lba;
	if (!secs || lba >= secs || n > secs - lba || n % 8) { fprintf(stderr, "intervalo invalido\n"); return 1; }
	int fd = _open(argv[3], _O_BINARY | _O_WRONLY | _O_CREAT, 0600);
	if (fd < 0) { perror(argv[3]); return 1; }
	int64_t have = _lseeki64(fd, 0, SEEK_END) / (CH*512) * (CH*512);
	_lseeki64(fd, have, SEEK_SET);
	uint32_t done = have / 512, start = done, errs = 0;
	double t0 = now(), tl = t0; double lim = argc == 5 ? atof(argv[4]) : 0; /* segundos; 0 = sem limite */
	while (done < n) {
		uint32_t c = n - done < CH ? n - done : CH; int k = 0;
		while (get(lba + done, c, b)) {
			errs++;
			if (++k >= 4) { fprintf(stderr, "falha permanente no setor %u\n", lba + done); return 3; }
			if (run(1, 0, 0)) return 2;
		}
		if (_write(fd, b, c*512) != (int)(c*512)) { perror("disco"); return 4; }
		done += c;
		double t = now();
		if ((lim && t - t0 > lim) || _access("PARAR", 0) == 0) { printf("parada limpa em %u/%u setores, %.2f MB/s, erros %u\n", done, n, (done-start)*512.0/(t-t0)/1e6, errs); break; }
		if (t - tl > 30 || done == n) { double v = (done-start)*512.0/(t-t0);
			printf("%u/%u setores %.1f%% %.2f MB/s faltam %.0f min, erros %u\n", done, n, 100.0*done/n, v/1e6, (n-done)*512.0/v/60, errs); tl = t; }
	}
	_close(fd);
	printf("trafego USB: %.0f%% do total\n", 100.0*usb/((done-start)*512.0+1));
	fim();
	return 0;
}
