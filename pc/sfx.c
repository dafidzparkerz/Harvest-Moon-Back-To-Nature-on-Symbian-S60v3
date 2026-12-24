/* (last argument 1: the second file has 22050 Hz too) sfx OUR.pcm(22050) FIRST_S REF.pcm(44100) FIRST_S SECONDS OUT.pgm: loudness every 0.1 s of both, and their spectra (ours above) */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
static double *rd(const char *f, double s, double len, int dec) { FILE *p = fopen(f, "rb"); int n = len * 22050, i, k; double *o = calloc(n, 8); short b[4]; fseek(p, (long)(s * 22050 * dec) * 4, 0); for (i = 0; i < n; i++) { double a = 0; for (k = 0; k < dec; k++) { if (fread(b, 4, 1, p) != 1) goto e; a += b[0] + b[1]; } o[i] = a / 2 / dec; } e: fclose(p); return o; }
#define N 512
static void fft(double *r, double *m) { int i, j, l; for (i = 1, j = 0; i < N; i++) { int b = N / 2; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { double t = r[i]; r[i] = r[j]; r[j] = t; } } for (l = 2; l <= N; l *= 2) for (i = 0; i < N; i += l) for (j = 0; j < l / 2; j++) { double a = -2 * M_PI * j / l, c = cos(a), s = sin(a), *x = r + i + j, *y = m + i + j, u = x[l / 2] * c - y[l / 2] * s, v = x[l / 2] * s + y[l / 2] * c; x[l / 2] = x[0] - u; y[l / 2] = y[0] - v; x[0] += u; y[0] += v; } }
int main(int c, char **v) { double len = atof(v[5]), *a = rd(v[1], atof(v[2]), len, 1), *b = rd(v[3], atof(v[4]), len, c > 7 ? atoi(v[7]) : 2); int n = len * 22050, h = 2205, i, k, q, W = 1800, H = 256; static unsigned char im[520][1800];
	for (i = 0; i * h + 10 * h <= n; i += 10) for (q = 0; q < 2; q++) { printf(q ? "      ref  " : "%5.1f port ", i / 10.); for (k = 0; k < 10; k++) { double s = 0, *p = (q ? b : a) + (i + k) * h; int j; for (j = 0; j < h; j++) s += p[j] * p[j]; printf(" %5.0f", sqrt(s / h)); } puts(""); }
	for (q = 0; q < 2; q++) for (i = 0; i < W; i++) { double r[N], m[N], *p = (q ? b : a) + (long)(n - N) * i / W; for (k = 0; k < N; k++) { r[k] = p[k] * (.5 - .5 * cos(2 * M_PI * k / N)); m[k] = 0; } fft(r, m); for (k = 0; k < H; k++) { double e = log10(hypot(r[k], m[k]) + 1) / 5.2 * 255; im[q * 262 + H - 1 - k][i] = e > 255 ? 255 : e; } }
	{ FILE *f = fopen(v[6], "wb"); fprintf(f, "P5 %d 520 255\n", W); fwrite(im, 1, sizeof im, f); fclose(f); } return 0; }
