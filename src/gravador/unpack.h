/* Refaz o bloco: paginas uniformes vem so como valor; devolve a soma do bloco inteiro */
static uint32_t unpack(uint32_t *buf, uint32_t pages, uint32_t map, volatile uint32_t *fill)
{
	uint32_t i, k = 0, sum = 0; int p;
	for (i = 0; i < pages; i++) k += map >> i & 1;
	for (p = (int)pages - 1; p >= 0; p--) {
		uint32_t *o = buf + p * 1024;
		if (map >> p & 1) { uint32_t *s = buf + --k * 1024; if (s != o) for (i = 0; i < 1024; i++) o[i] = s[i]; }
		else { uint32_t v = fill[p]; for (i = 0; i < 1024; i++) o[i] = v; }
	}
	for (i = 0; i < pages * 1024; i++) sum = (sum << 1 | sum >> 31) + buf[i];
	return sum;
}
