/* The iPod's buzz and click on the iPhone (3.0.6). Our own code.
 * The buzz: iOS 4's own buzz (sound 4095), cut off at once: that's what gave short buzzes on an iPhone 4
 * (the 3.0.5 test, "2"). 3.0.7: shorter (3.0.6's felt too long on a phone), and cut off by its own timer, not when the
 * iPod's loop gets to it. A press and a let-go close together make one buzz, not two.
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
#include <pthread.h>
#include <time.h>
#include <sys/time.h>
#ifdef __APPLE__
#include <dlfcn.h>
#endif

#define VIBRATE 4095u
#define ONE_BUZZ 150000 /* (us) a let-go this soon after a press: no second buzz */
#define WHEEL_GAP 90000 /* (us) the wheel: not more than about 11 buzzes a second */
static struct {
	int on, cut;              /* 1: iOS 4's sound is there; 1: a buzz can be cut off */
	uint32_t click;           /* its click sound (0: none) */
	uint64_t started, clicked;
	unsigned buzzes, clicks, ms;
	int stop_said, stop_late; /* what the first cut-off said; how late it was (ms) */
	void (*play)(uint32_t);
	int32_t (*stop)(uint32_t);
	int log;
	pthread_t th; pthread_mutex_t mu; pthread_cond_t cv; uint64_t due; int th_on, stops;
} s = {.mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER, .stop_said = 1};

static void note(const char *what, uint64_t us) { if (s.log) fprintf(stderr, "snd %llu %s\n", (unsigned long long)(us / 1000), what); }
static uint64_t now_us(void) { struct timeval t; gettimeofday(&t, NULL); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_usec; }

static void cut_now(void) {
	int32_t r = 0;
#ifdef __APPLE__
	if (s.stop) r = s.stop(VIBRATE);
#endif
	pthread_mutex_lock(&s.mu);
	s.stops++;
	if (s.stop_said == 1) s.stop_said = (int)r;
	pthread_mutex_unlock(&s.mu);
}
/* the buzz's timer: it cuts the buzz off on time, whatever the iPod is doing */
static void *timer(void *a) {
	(void)a;
	pthread_mutex_lock(&s.mu);
	for (;;) {
		while (!s.due) pthread_cond_wait(&s.cv, &s.mu);
		{
			uint64_t n = now_us();
			if (n < s.due) {
				struct timespec ts; uint64_t d = s.due;
				ts.tv_sec = (time_t)(d / 1000000u), ts.tv_nsec = (long)(d % 1000000u) * 1000;
				pthread_cond_timedwait(&s.cv, &s.mu, &ts);
				continue;
			}
			if (s.stop_late < 0 || (int)((n - s.due) / 1000) > s.stop_late) s.stop_late = (int)((n - s.due) / 1000);
		}
		s.due = 0;
		pthread_mutex_unlock(&s.mu);
		cut_now();
		pthread_mutex_lock(&s.mu);
	}
	return NULL;
}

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

const char *snd_start(const char *folder, unsigned ms) {
	char path[1100];
	s.log = getenv("SND_LOG") && *getenv("SND_LOG") == '1';
	s.ms = ms ? ms : 1, s.stop_late = -1;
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
		if (!pthread_create(&s.th, NULL, timer, NULL)) s.cut = 1, s.th_on = 1; else return "no timer for the buzz";
		if (!mk || !url || !(u = url(NULL, path, (long)strlen(path), 0)) || mk(u, &s.click)) { s.click = 0; return "no click sound"; }
	}
#else
	s.on = 1, s.click = 1, s.cut = 1;
	if (!pthread_create(&s.th, NULL, timer, NULL)) s.th_on = 1; else return "no timer for the buzz";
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

/* a press, a let-go or a step of the wheel: one short buzz. A let-go soon after a press: none (it was one tap) */
void snd_buzz(uint64_t us, int kind) {
	if (!s.on || !s.cut) return;
	if (s.started && us - s.started < (kind == SND_WHEEL ? WHEEL_GAP : ONE_BUZZ)) { note(kind == SND_LETGO ? "let go: one buzz" : "too soon", us); return; }
	pthread_mutex_lock(&s.mu);
	play(VIBRATE);
	s.due = now_us() + (uint64_t)s.ms * 1000;
	pthread_cond_signal(&s.cv);
	s.started = us, s.buzzes++;
	pthread_mutex_unlock(&s.mu);
	note("buzz", us);
}

void snd_click(uint64_t us) {
	if (!s.on || !s.click || (s.clicked && us - s.clicked < 15000)) return; /* (not more than about 60 a second) */
	play(s.click), s.clicked = us, s.clicks++;
	note("click", us);
}

void snd_end(void) {
	pthread_mutex_lock(&s.mu);
	if (s.due) s.due = 0, pthread_mutex_unlock(&s.mu), cut_now();
	else pthread_mutex_unlock(&s.mu);
}

void snd_say(char *out, size_t n) {
	pthread_mutex_lock(&s.mu);
	snprintf(out, n, "%u clicks, %u buzzes of %u ms, %d cut off (the first said %d, at most %d ms late)", s.clicks, s.buzzes, s.ms, s.stops, s.stop_said == 1 ? 0 : s.stop_said, s.stop_late < 0 ? 0 : s.stop_late);
	pthread_mutex_unlock(&s.mu);
}
void snd_count(unsigned *buzzes, unsigned *clicks) { pthread_mutex_lock(&s.mu); *buzzes = s.buzzes, *clicks = s.clicks; pthread_mutex_unlock(&s.mu); }
