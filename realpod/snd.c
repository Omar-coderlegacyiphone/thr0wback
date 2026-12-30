/* The iPod's buzz and click on the iPhone (3.0.6). Our own code.
 * The buzz: iOS 4's own buzz (sound 4095), cut off after a moment: that's what gave short buzzes on an iPhone 4
 * (the 3.0.5 test, "2"). A press and a let-go close together make one longer buzz, not two.
 * The click: the iPod asks its little speaker to click; here a short tick, played the way iOS 4 plays its keyboard
 * click (a system sound: that's what was heard in the 3.0.5 test, "6"). iOS 4 puts it on the earphones when they are
 * in. It's quiet when the side switch is on silent, like the keyboard.
 * Off the iPhone (the tests on Linux): nothing is played, and with SND_LOG=1 each step is written down. */
#include "snd.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#ifdef __APPLE__
#include <dlfcn.h>
#endif

#define VIBRATE 4095u
static struct {
	int on, cut;              /* 1: iOS 4's sound is there; 1: a buzz can be cut off */
	uint32_t click;           /* its click sound (0: none) */
	uint64_t stop_at, stopped, clicked, started;
	unsigned buzzes, clicks;
	void (*play)(uint32_t);
	int32_t (*stop)(uint32_t);
	int log;
} s;

static void note(const char *what, uint64_t us) { if (s.log) fprintf(stderr, "snd %llu %s\n", (unsigned long long)(us / 1000), what); }

/* a tick like the iPod's little speaker: 4 ms, a sharp start that fades (no dividing) */
static int click_file(const char *path) {
	enum { N = 176 };
	uint8_t w[44 + N * 2];
	uint32_t k, seed = 4321u, rate = 44100, bytes = N * 2;
	int fd;
	memcpy(w, "RIFF", 4); w[4] = (uint8_t)((36 + bytes) & 255), w[5] = (uint8_t)((36 + bytes) >> 8), w[6] = w[7] = 0;
	memcpy(w + 8, "WAVEfmt ", 8); w[16] = 16, w[17] = w[18] = w[19] = 0; w[20] = 1, w[21] = 0; w[22] = 1, w[23] = 0;
	w[24] = (uint8_t)(rate & 255), w[25] = (uint8_t)(rate >> 8 & 255), w[26] = w[27] = 0;
	w[28] = (uint8_t)((rate * 2) & 255), w[29] = (uint8_t)((rate * 2) >> 8 & 255), w[30] = (uint8_t)((rate * 2) >> 16), w[31] = 0;
	w[32] = 2, w[33] = 0, w[34] = 16, w[35] = 0; memcpy(w + 36, "data", 4);
	w[40] = (uint8_t)(bytes & 255), w[41] = (uint8_t)(bytes >> 8), w[42] = w[43] = 0;
	for (k = 0; k < N; k++) {
		int v;
		seed = seed * 1103515245u + 12345u;
		v = (((int)((seed >> 16) & 0x7fff) - 16384) * (int)(N - k)) >> 8; /* a little noise, fading */
		if (k < 12) v += 20000 - (int)k * 1500; /* the sharp start */
		if (v > 32767) v = 32767;
		if (v < -32768) v = -32768;
		w[44 + 2 * k] = (uint8_t)(v & 255), w[45 + 2 * k] = (uint8_t)((v >> 8) & 255);
	}
	if ((fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return 1;
	if (write(fd, w, sizeof w) != (ssize_t)sizeof w) { close(fd); return 1; }
	return close(fd) != 0;
}

const char *snd_start(const char *folder) {
	char path[1100];
	s.log = getenv("SND_LOG") && *getenv("SND_LOG") == '1';
	snprintf(path, sizeof path, "%s/click.wav", folder);
	if (click_file(path)) return "can't write its click";
#ifdef __APPLE__
	{
		void *at = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_NOW),
		     *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW);
		int32_t (*mk)(const void *, uint32_t *) = at ? (int32_t (*)(const void *, uint32_t *))dlsym(at, "AudioServicesCreateSystemSoundID") : NULL;
		const void *(*url)(const void *, const char *, long, uint8_t) = cf ? (const void *(*)(const void *, const char *, long, uint8_t))dlsym(cf, "CFURLCreateFromFileSystemRepresentation") : NULL;
		const void *u;
		s.play = at ? (void (*)(uint32_t))dlsym(at, "AudioServicesPlaySystemSound") : NULL;
		s.stop = at ? (int32_t (*)(uint32_t))dlsym(at, "AudioServicesStopSystemSound") : NULL;
		if (!s.play) return "no iOS 4 sound";
		s.on = 1;
		if (!s.stop) return "no way to cut off the buzz";
		s.cut = 1;
		if (!mk || !url || !(u = url(NULL, path, (long)strlen(path), 0)) || mk(u, &s.click)) { s.click = 0; return "no click sound"; }
	}
#else
	s.on = 1, s.click = 1, s.cut = 1;
#endif
	return NULL;
}

static void play(uint32_t id) {
#ifdef __APPLE__
	if (s.play) s.play(id);
#else
	(void)id;
#endif
}

/* a press or a let-go: a short buzz. While one buzzes (or one just ended), it's made longer: one buzz, not two */
void snd_buzz(uint64_t us, unsigned ms) {
	uint64_t end = us + (uint64_t)ms * 1000;
	if (!s.on || !s.cut) return;
	if (s.stop_at) { if (end > s.stop_at) s.stop_at = end; note("longer", us); return; }
	if (s.stopped && us - s.stopped < 60000 && us - s.started < 250000) { /* just ended: on again right away, it feels like one */
		play(VIBRATE), s.stop_at = end; note("again: one buzz", us); return;
	}
	play(VIBRATE), s.stop_at = end, s.started = us, s.buzzes++;
	note("buzz", us);
}

void snd_time(uint64_t us) {
	if (s.stop_at && us >= s.stop_at) {
#ifdef __APPLE__
		if (s.stop) (void)s.stop(VIBRATE);
#endif
		s.stop_at = 0, s.stopped = us;
		note("off", us);
	}
}

void snd_click(uint64_t us) {
	if (!s.on || !s.click || (s.clicked && us - s.clicked < 15000)) return; /* (not more than about 60 a second) */
	play(s.click), s.clicked = us, s.clicks++;
	note("click", us);
}

void snd_end(void) {
	if (s.stop_at) {
#ifdef __APPLE__
		if (s.stop) (void)s.stop(VIBRATE);
#endif
		s.stop_at = 0;
	}
}

void snd_count(unsigned *buzzes, unsigned *clicks) { *buzzes = s.buzzes, *clicks = s.clicks; }
