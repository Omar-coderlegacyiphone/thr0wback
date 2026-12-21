/*
 * serve_file -- serves exactly one local file over plain HTTP to exactly
 * one connection, then exits. Meant for pulling a file off this device
 * onto another one on the same WiFi network via a normal browser, when
 * there's no cable, no cloud app, and the file's too big to email.
 *
 * Not a real web server: ignores the request path entirely (always sends
 * back the one file given on the command line), no concurrency, no
 * persistence. That's intentional -- this is a one-shot local transfer
 * tool, not a service.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int main(int argc, char *argv[]) {
	if (argc != 3) {
		fprintf(stderr, "usage: %s <file-to-serve> <port>\n", argv[0]);
		return 1;
	}
	const char *filepath = argv[1];
	int port = atoi(argv[2]);

	FILE *f = fopen(filepath, "rb");
	if (!f) {
		fprintf(stderr, "[-] can't open %s\n", filepath);
		return 1;
	}
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);

	int srv = socket(AF_INET, SOCK_STREAM, 0);
	if (srv < 0) {
		fprintf(stderr, "[-] socket() failed\n");
		return 1;
	}
	int yes = 1;
	setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

	struct sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = INADDR_ANY;
	addr.sin_port = htons((uint16_t)port);

	if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
		fprintf(stderr, "[-] bind() failed -- port already in use?\n");
		return 1;
	}
	listen(srv, 1);

	fprintf(stderr, "[+] serving %s (%ld bytes) on port %d\n", filepath, size, port);
	fprintf(stderr, "[+] waiting for one connection...\n");

	struct sockaddr_in cliaddr;
	socklen_t clilen = sizeof(cliaddr);
	int cli = accept(srv, (struct sockaddr *)&cliaddr, &clilen);
	if (cli < 0) {
		fprintf(stderr, "[-] accept() failed\n");
		return 1;
	}
	fprintf(stderr, "[+] connection from %s\n", inet_ntoa(cliaddr.sin_addr));

	/* read and discard whatever the browser sent -- we don't care about the path */
	char reqbuf[4096];
	read(cli, reqbuf, sizeof(reqbuf));

	char header[256];
	int hlen = snprintf(header, sizeof(header),
		"HTTP/1.0 200 OK\r\n"
		"Content-Type: application/octet-stream\r\n"
		"Content-Disposition: attachment; filename=\"decrypted.dmg\"\r\n"
		"Content-Length: %ld\r\n"
		"Connection: close\r\n\r\n",
		size);
	write(cli, header, (size_t)hlen);

	char buf[65536];
	size_t n;
	long total = 0;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
		write(cli, buf, n);
		total += (long)n;
	}

	fclose(f);
	close(cli);
	close(srv);
	fprintf(stderr, "[+] sent %ld bytes\n", total);
	return 0;
}
