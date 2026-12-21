#define _XOPEN_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <ucontext.h>
#include <string.h>

static void handler(int sig, siginfo_t *info, void *context) {
	ucontext_t *uc = (ucontext_t *)context;
	char buf[256];
	int len;
	unsigned int pc = 0, lr = 0, far = 0, fsr = 0, exc = 0;
	if (uc && uc->uc_mcontext) {
		pc  = uc->uc_mcontext->__ss.__pc;
		lr  = uc->uc_mcontext->__ss.__lr;
		far = uc->uc_mcontext->__es.__far;
		fsr = uc->uc_mcontext->__es.__fsr;
		exc = uc->uc_mcontext->__es.__exception;
	}
	len = snprintf(buf, sizeof(buf),
		"[crash] sig=%d pc=0x%08x lr=0x%08x far=0x%08x fsr=0x%08x exc=0x%08x si_addr=%p\n",
		sig, pc, lr, far, fsr, exc, info ? info->si_addr : (void*)0);
	write(1, buf, (unsigned int)len);
	_exit(100 + sig);
}

int main(int argc, char *argv[]) {
	write(1, "[p1] process started\n", 22);

	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_sigaction = handler;
	sa.sa_flags = SA_SIGINFO;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGILL, &sa, NULL);
	sigaction(SIGBUS, &sa, NULL);
	sigaction(SIGSEGV, &sa, NULL);
	sigaction(SIGTRAP, &sa, NULL);

	write(1, "[p2] handlers installed\n", 24);

	setvbuf(stdout, NULL, _IONBF, 0);
	write(1, "[p3] setvbuf done\n", 19);

	printf("[p4] printf works, argc=%d\n", argc);
	write(1, "[p5] survived printf\n", 21);

	return 0;
}
