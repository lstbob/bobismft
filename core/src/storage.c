#include "storage.h"
#include "date_utils.h"
#include "meal_plan.h"
#include "sanitize.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define MAGIC 0x4F484F42u
#define VERSION 2
#define PATH_MAX_LEN 4096

#define OFF_CHECKSUM 5
#define OFF_SUM_START 6
#define OFF_DATE 6
#define HEADER_SIZE (4 + 1 + 1 + 12)
#define MEAL_RECORD_SIZE (MAX_MEAL_NAME_LEN + MAX_INGREDIENTS * MAX_INGREDIENT_LEN + 4)
#define MIN_FILE_SIZE (HEADER_SIZE + SLOT_COUNT)
#define MAX_FILE_SIZE (MIN_FILE_SIZE + SLOT_COUNT * MEAL_RECORD_SIZE)

static char g_dir[PATH_MAX_LEN];

static void put_u32le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void put_i32le(uint8_t *p, int v) { put_u32le(p, (uint32_t)v); }
static int get_i32le(const uint8_t *p) { return (int)get_u32le(p); }

static uint8_t compute_checksum(const uint8_t *data, size_t len) {
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) {
        sum ^= data[i];
    }
    return sum;
}

static bool file_path(Date date, char *buf, size_t size) {
    if (!date_valid(date)) return false;
    int n = snprintf(buf, size, "%s/%04d-%02d-%02d.ohb", g_dir,
                     date.year, date.month, date.day);
    return n >= 0 && (size_t)n < size;
}

static bool make_dirs(const char *path) {
    char tmp[PATH_MAX_LEN];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return false;
    memcpy(tmp, path, len + 1);
    for (size_t i = 1; i < len; i++) {
        if (tmp[i] != '/') continue;
        tmp[i] = '\0';
        if (mkdir(tmp, 0700) == -1 && errno != EEXIST) return false;
        tmp[i] = '/';
    }
    if (mkdir(tmp, 0700) == -1 && errno != EEXIST) return false;
    return true;
}

bool storage_init(void) {
    const char *env = getenv("BOBISMFT_DATA_DIR");
    const char *xdg = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int n;

    if (env && env[0]) {
        n = snprintf(g_dir, sizeof(g_dir), "%s", env);
    } else if (xdg && xdg[0] == '/') {
        n = snprintf(g_dir, sizeof(g_dir), "%s/bobismft", xdg);
    } else if (home && home[0] == '/') {
        n = snprintf(g_dir, sizeof(g_dir), "%s/.local/share/bobismft", home);
    } else {
        return false;
    }
    if (n < 0 || (size_t)n >= sizeof(g_dir)) return false;

    if (!make_dirs(g_dir)) return false;

    struct stat st;
    if (stat(g_dir, &st) == -1) return false;
    return S_ISDIR(st.st_mode) && st.st_uid == geteuid();
}

const char *storage_dir(void) {
    return g_dir;
}

static bool write_all(int fd, const uint8_t *data, size_t len) {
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

static bool write_atomic(const char *path, const uint8_t *data, size_t len) {
    char tmp[PATH_MAX_LEN];
    int n = snprintf(tmp, sizeof(tmp), "%s/.tmp-XXXXXX", g_dir);
    if (n < 0 || (size_t)n >= sizeof(tmp)) return false;

    int fd = mkstemp(tmp);
    if (fd == -1) return false;

    if (!write_all(fd, data, len) || fsync(fd) == -1) {
        close(fd);
        unlink(tmp);
        return false;
    }
    if (close(fd) == -1) {
        unlink(tmp);
        return false;
    }
    if (rename(tmp, path) == -1) {
        unlink(tmp);
        return false;
    }
    return true;
}

static size_t put_meal(uint8_t *p, const Meal *m) {
    uint8_t *start = p;
    memset(p, 0, MEAL_RECORD_SIZE);
    snprintf((char *)p, MAX_MEAL_NAME_LEN, "%s", m->name);
    sanitize_string((char *)p, MAX_MEAL_NAME_LEN);
    p += MAX_MEAL_NAME_LEN;

    int count = m->ingredient_count;
    if (count < 0) count = 0;
    if (count > MAX_INGREDIENTS) count = MAX_INGREDIENTS;
    for (int j = 0; j < count; j++) {
        snprintf((char *)p, MAX_INGREDIENT_LEN, "%s", m->ingredients[j]);
        sanitize_string((char *)p, MAX_INGREDIENT_LEN);
        p += MAX_INGREDIENT_LEN;
    }
    p = start + MAX_MEAL_NAME_LEN + MAX_INGREDIENTS * MAX_INGREDIENT_LEN;
    put_i32le(p, count);
    return MEAL_RECORD_SIZE;
}

bool save_day_plan(const DayPlan *plan) {
    if (!plan || !date_valid(plan->date)) return false;

    char path[PATH_MAX_LEN];
    if (!file_path(plan->date, path, sizeof(path))) return false;

    uint8_t buf[MAX_FILE_SIZE];
    memset(buf, 0, sizeof(buf));
    put_u32le(buf, MAGIC);
    buf[4] = VERSION;
    put_i32le(buf + OFF_DATE, plan->date.year);
    put_i32le(buf + OFF_DATE + 4, plan->date.month);
    put_i32le(buf + OFF_DATE + 8, plan->date.day);

    size_t pos = HEADER_SIZE;
    for (int i = 0; i < SLOT_COUNT; i++) {
        buf[pos++] = plan->has_meal[i] ? 1 : 0;
        if (plan->has_meal[i]) {
            pos += put_meal(buf + pos, &plan->meals[i]);
        }
    }

    buf[OFF_CHECKSUM] = compute_checksum(buf + OFF_SUM_START, pos - OFF_SUM_START);
    return write_atomic(path, buf, pos);
}

static bool read_file(const char *path, uint8_t **out, size_t *out_size) {
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd == -1) return false;

    struct stat st;
    if (fstat(fd, &st) == -1 || !S_ISREG(st.st_mode) || st.st_size < 0 ||
        (size_t)st.st_size < MIN_FILE_SIZE ||
        (size_t)st.st_size > MAX_FILE_SIZE) {
        close(fd);
        return false;
    }

    size_t size = (size_t)st.st_size;
    uint8_t *buf = (uint8_t *)malloc(size);
    if (!buf) {
        close(fd);
        return false;
    }

    size_t got = 0;
    while (got < size) {
        ssize_t n = read(fd, buf + got, size - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        got += (size_t)n;
    }
    close(fd);
    if (got != size) {
        free(buf);
        return false;
    }
    *out = buf;
    *out_size = size;
    return true;
}

static void get_meal(const uint8_t *p, Meal *m) {
    memcpy(m->name, p, MAX_MEAL_NAME_LEN);
    m->name[MAX_MEAL_NAME_LEN - 1] = '\0';
    sanitize_string(m->name, MAX_MEAL_NAME_LEN);
    p += MAX_MEAL_NAME_LEN;

    int count = get_i32le(p + MAX_INGREDIENTS * MAX_INGREDIENT_LEN);
    m->ingredient_count = count;
    for (int j = 0; j < MAX_INGREDIENTS; j++) {
        if (j < count) {
            memcpy(m->ingredients[j], p + j * MAX_INGREDIENT_LEN, MAX_INGREDIENT_LEN);
            m->ingredients[j][MAX_INGREDIENT_LEN - 1] = '\0';
            sanitize_string(m->ingredients[j], MAX_INGREDIENT_LEN);
        } else {
            memset(m->ingredients[j], 0, MAX_INGREDIENT_LEN);
        }
    }
}

static bool parse_day_plan(const uint8_t *buf, size_t size, Date date, DayPlan *out) {
    if (get_u32le(buf) != MAGIC) return false;
    if (buf[4] != VERSION) return false;
    if (compute_checksum(buf + OFF_SUM_START, size - OFF_SUM_START) != buf[OFF_CHECKSUM]) return false;

    Date stored = {get_i32le(buf + OFF_DATE), get_i32le(buf + OFF_DATE + 4),
                   get_i32le(buf + OFF_DATE + 8)};
    if (!date_valid(stored) || date_cmp(stored, date) != 0) return false;

    size_t pos = HEADER_SIZE;
    size_t expected = MIN_FILE_SIZE;
    for (int i = 0; i < SLOT_COUNT; i++) {
        if (pos >= size) return false;
        uint8_t has = buf[pos++];
        if (has > 1) return false;
        if (has) {
            expected += MEAL_RECORD_SIZE;
            if (expected > size) return false;
            int count = get_i32le(buf + pos + MAX_MEAL_NAME_LEN +
                                  MAX_INGREDIENTS * MAX_INGREDIENT_LEN);
            if (count < 0 || count > MAX_INGREDIENTS) return false;
            out->has_meal[i] = true;
            get_meal(buf + pos, &out->meals[i]);
            pos += MEAL_RECORD_SIZE;
        }
    }
    if (expected != size) return false;

    out->date = stored;
    return true;
}

bool load_day_plan(Date date, DayPlan *out) {
    day_plan_clear(out);

    char path[PATH_MAX_LEN];
    if (!file_path(date, path, sizeof(path))) return false;

    uint8_t *buf = NULL;
    size_t size = 0;
    if (!read_file(path, &buf, &size)) return false;

    bool ok = parse_day_plan(buf, size, date, out);
    free(buf);
    if (!ok) day_plan_clear(out);
    return ok;
}

bool plan_exists(Date date) {
    char path[PATH_MAX_LEN];
    if (!file_path(date, path, sizeof(path))) return false;
    struct stat st;
    return lstat(path, &st) == 0 && S_ISREG(st.st_mode);
}

int list_plans_in_range(Date start, Date end, Date *out, size_t max_count) {
    int count = 0;
    Date current = start;

    while (date_cmp(current, end) <= 0 && (size_t)count < max_count) {
        if (plan_exists(current)) {
            out[count] = current;
            count++;
        }
        current = add_days(current, 1);
    }

    return count;
}
