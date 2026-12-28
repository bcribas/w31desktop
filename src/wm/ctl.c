// w31ctl: manda um comando ao window manager. Ex.: w31ctl list | w31ctl desktop 3 | w31ctl subscribe
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "uso: w31ctl list | subscribe | <acao> [argumento] | win-focus|win-close|win-minimize|win-restore|win-maximize <id> | win-send <id> N | win-at <id> x y l a\n");
		return 2;
	}
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	const char *r = getenv("XDG_RUNTIME_DIR");
	snprintf(a.sun_path, sizeof a.sun_path, "%s/w31.sock", r ? r : "");
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (connect(fd, (void *)&a, sizeof a) < 0) { perror("w31ctl"); return 1; }
	char line[1024] = "", buf[4096];
	for (int i = 1; i < argc; i++) {
		if (strlen(line) + strlen(argv[i]) + 3 > sizeof line) { fprintf(stderr, "w31ctl: comando longo demais\n"); return 2; }
		if (i > 1) strcat(line, " ");
		strcat(line, argv[i]);
	}
	strcat(line, "\n");
	if (write(fd, line, strlen(line)) < 0) { perror("w31ctl"); return 1; }
	ssize_t n;
	bool bad = false;
	while ((n = read(fd, buf, sizeof buf)) > 0) {
		if (!strncmp(buf, "erro", 4) || !strncmp(buf, "comando desc", 12)) bad = true;
		fwrite(buf, 1, n, stdout);
		fflush(stdout);
	}
	return bad;
}
