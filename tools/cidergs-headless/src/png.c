// Minimal PNG writer: 8-bit RGB, stored (uncompressed) deflate blocks. No dependencies.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "png.h"

static uint32_t g_crc_tab[256];

static void crc_init(void)
{
	uint32_t c;
	int n, k;
	if(g_crc_tab[1]) return;
	for(n = 0; n < 256; n++) {
		c = (uint32_t)n;
		for(k = 0; k < 8; k++) c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
		g_crc_tab[n] = c;
	}
}

static uint32_t crc_update(uint32_t crc, const unsigned char *p, size_t n)
{
	size_t i;
	for(i = 0; i < n; i++) crc = g_crc_tab[(crc ^ p[i]) & 0xff] ^ (crc >> 8);
	return crc;
}

static void put32(unsigned char *p, uint32_t v)
{
	p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

static int chunk(FILE *f, const char *type, const unsigned char *data, uint32_t len)
{
	unsigned char hdr[8], tail[4];
	uint32_t crc;
	put32(hdr, len);
	hdr[4] = type[0]; hdr[5] = type[1]; hdr[6] = type[2]; hdr[7] = type[3];
	crc = crc_update(0xffffffffu, hdr + 4, 4);
	crc = crc_update(crc, data, len) ^ 0xffffffffu;
	put32(tail, crc);
	if(fwrite(hdr, 1, 8, f) != 8) return 1;
	if(len && fwrite(data, 1, len, f) != len) return 1;
	return fwrite(tail, 1, 4, f) != 4;
}

// px: width*height pixels, row stride `stride` pixels, value 0x00RRGGBB.
int png_write_rgb(const char *path, const uint32_t *px, int width, int height, int stride)
{
	static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
	size_t rawlen = (size_t)height * (1 + (size_t)width * 3), pos, n;
	unsigned char *raw, *z, ihdr[13];
	size_t zcap, zlen = 0;
	uint32_t a = 1, b = 0;
	FILE *f;
	int x, y, err;

	crc_init();
	raw = malloc(rawlen);
	zcap = rawlen + (rawlen / 65535 + 1) * 5 + 6 + 4;
	z = malloc(zcap);
	if(!raw || !z) { free(raw); free(z); return 1; }
	pos = 0;
	for(y = 0; y < height; y++) {
		raw[pos++] = 0;
		for(x = 0; x < width; x++) {
			uint32_t p = px[(size_t)y * stride + x];
			raw[pos++] = (p >> 16) & 0xff;
			raw[pos++] = (p >> 8) & 0xff;
			raw[pos++] = p & 0xff;
		}
	}
	for(pos = 0; pos < rawlen; pos++) {
		a = (a + raw[pos]) % 65521u;
		b = (b + a) % 65521u;
	}
	z[zlen++] = 0x78; z[zlen++] = 0x01;
	for(pos = 0; pos < rawlen || rawlen == 0; ) {
		n = rawlen - pos;
		if(n > 65535) n = 65535;
		z[zlen++] = (pos + n >= rawlen) ? 1 : 0;
		z[zlen++] = n & 0xff; z[zlen++] = n >> 8;
		z[zlen++] = ~n & 0xff; z[zlen++] = (~n >> 8) & 0xff;
		for(size_t i = 0; i < n; i++) z[zlen++] = raw[pos + i];
		pos += n;
		if(rawlen == 0) break;
	}
	put32(z + zlen, (b << 16) | a); zlen += 4;

	put32(ihdr, width); put32(ihdr + 4, height);
	ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
	f = fopen(path, "wb");
	err = 1;
	if(f) {
		err = (fwrite(sig, 1, 8, f) != 8) || chunk(f, "IHDR", ihdr, 13) ||
			chunk(f, "IDAT", z, (uint32_t)zlen) || chunk(f, "IEND", 0, 0);
		if(fclose(f)) err = 1;
	}
	free(raw); free(z);
	return err;
}
