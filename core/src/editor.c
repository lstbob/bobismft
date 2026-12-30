#include "editor.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

static bool find_in_path(const char *name) {
    const char *path = getenv("PATH");
    if (!path || !path[0]) return false;

    char buf[1024];
    const char *p = path;
    while (*p) {
        const char *colon = strchr(p, ':');
        size_t len = colon ? (size_t)(colon - p) : strlen(p);
        size_t name_len = strlen(name);
        if (len > 0 && len + 1 + name_len + 1 <= sizeof(buf)) {
            memcpy(buf, p, len);
            buf[len] = '/';
            memcpy(buf + len + 1, name, name_len + 1);
            if (access(buf, X_OK) == 0) return true;
        }
        if (!colon) break;
        p = colon + 1;
    }
    return false;
}

static const char *find_editor(void) {
    const char *env = getenv("VISUAL");
    if (env && env[0]) return env;
    env = getenv("EDITOR");
    if (env && env[0]) return env;

    if (find_in_path("nvim")) return "nvim";
    if (find_in_path("vim"))  return "vim";
    return "vi";
}

static bool write_all(int fd, const char *data, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, data, len);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        data += n;
        len -= (size_t)n;
    }
    return true;
}

static bool read_all(int fd, char *buf, size_t len) {
    size_t got = 0;
    while (got < len) {
        ssize_t n = read(fd, buf + got, len - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) break;
        got += (size_t)n;
    }
    return got == len;
}

bool open_editor(const char *initial_content, size_t initial_len,
                 char **out_content, size_t *out_len) {
    const char *tmpdir = getenv("TMPDIR");
    if (!tmpdir || tmpdir[0] != '/') tmpdir = "/tmp";

    char template[4096];
    int tn = snprintf(template, sizeof(template), "%s/bobismft_XXXXXX", tmpdir);
    if (tn < 0 || (size_t)tn >= sizeof(template)) return false;

    int fd = mkstemp(template);
    if (fd == -1) return false;

    if (initial_content && initial_len > 0) {
        if (!write_all(fd, initial_content, initial_len)) {
            close(fd);
            unlink(template);
            return false;
        }
    }
    close(fd);

    char cmd[4096];
    int cn = snprintf(cmd, sizeof(cmd), "%s \"$1\"", find_editor());
    if (cn < 0 || (size_t)cn >= sizeof(cmd)) {
        unlink(template);
        return false;
    }

    pid_t pid = fork();
    if (pid == -1) {
        unlink(template);
        return false;
    }

    if (pid == 0) {
        execl("/bin/sh", "sh", "-c", cmd, "sh", template, (char *)NULL);
        _exit(127);
    }

    int status;
    pid_t w;
    do {
        w = waitpid(pid, &status, 0);
    } while (w == -1 && errno == EINTR);

    if (w == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        unlink(template);
        return false;
    }

    int rfd = open(template, O_RDONLY | O_CLOEXEC);
    if (rfd == -1) { unlink(template); return false; }

    struct stat st;
    if (fstat(rfd, &st) == -1 || !S_ISREG(st.st_mode) ||
        st.st_size < 0 || (unsigned long long)st.st_size > EDITOR_MAX_BYTES) {
        close(rfd);
        unlink(template);
        return false;
    }

    size_t size = (size_t)st.st_size;
    char *content = (char *)malloc(size + 1);
    if (!content) { close(rfd); unlink(template); return false; }

    if (size > 0 && !read_all(rfd, content, size)) {
        free(content);
        close(rfd);
        unlink(template);
        return false;
    }
    close(rfd);
    unlink(template);

    content[size] = '\0';
    *out_content = content;
    *out_len = size;
    return true;
}
