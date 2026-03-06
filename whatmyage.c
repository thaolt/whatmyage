#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <pwd.h>
#include <time.h>
#include <sys/stat.h>
#include <errno.h>
#include <ctype.h>
#include <limits.h>

#ifndef DATA_FILE
#define DATA_FILE "/etc/users.age"
#endif

#ifndef ALLOW_USER_SET
#define ALLOW_USER_SET 1
#endif

static const struct {
    int min_age;
    const char *label;
} BRACKETS[] = {
    { 0,   "0-12" },
    { 13,  "13-15" },
    { 16,  "16-17" },
    { 18,  "18-20" },
    { 21,  "21+" },
    { 0,   NULL }
};

#define BRACKETS_SIZE (sizeof(BRACKETS) / sizeof(BRACKETS[0]))

static int check_data_file(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        if (errno == ENOENT) {
            return 0;
        }
        fprintf(stderr, "Error: Cannot stat %s: %s\n", path, strerror(errno));
        return -1;
    }

    if (st.st_uid != 0) {
        fprintf(stderr, "Error: %s must be owned by root (uid=%d, found uid=%d)\n",
                path, 0, (int)st.st_uid);
        return -1;
    }

    if ((st.st_mode & 07777) != 0600) {
        fprintf(stderr, "Error: %s must have permissions 0600 (found %04o)\n",
                path, (int)(st.st_mode & 07777));
        return -1;
    }

    return 0;
}

static int is_valid_yob(const char *s) {
    (void)s;
    if (!s || *s == '\0') return 0;
    while (*s) {
        if (!isdigit((unsigned char)*s)) return 0;
        s++;
    }
    return 1;
}

static int set_yob(const char *path, const char *username, const char *yob_str) {
    FILE *rf = fopen(path, "r");
    char *buffer = NULL;
    size_t buffer_size = 0;
    size_t buffer_len = 0;
    int found = 0;

    if (rf) {
        char line[256];
        while (fgets(line, sizeof(line), rf)) {
            char name[128];
            int yob;
            if (sscanf(line, "%127[^:]:%d", name, &yob) == 2) {
                size_t needed;
                if (strcmp(name, username) == 0) {
                    found = 1;
                    needed = snprintf(NULL, 0, "%s:%s\n", username, yob_str) + 1;
                } else {
                    needed = snprintf(NULL, 0, "%s:%d\n", name, yob) + 1;
                }
                char *new = realloc(buffer, buffer_size + needed);
                if (!new) {
                    free(buffer);
                    fclose(rf);
                    return -1;
                }
                buffer = new;
                buffer_size += needed;
                size_t remaining = buffer_size - buffer_len;
                if (strcmp(name, username) == 0) {
                    buffer_len += snprintf(buffer + buffer_len, remaining, "%s:%s\n", username, yob_str);
                } else {
                    buffer_len += snprintf(buffer + buffer_len, remaining, "%s:%d\n", name, yob);
                }
            } else {
                size_t len = strlen(line);
                char *new = realloc(buffer, buffer_size + len + 1);
                if (!new) {
                    free(buffer);
                    fclose(rf);
                    return -1;
                }
                buffer = new;
                memcpy(buffer + buffer_len, line, len + 1);
                buffer_len += len;
                buffer_size += len + 1;
            }
        }
        fclose(rf);
    }

    if (!found) {
        size_t needed = snprintf(NULL, 0, "%s:%s\n", username, yob_str) + 1;
        char *new = realloc(buffer, buffer_size + needed);
        if (!new) {
            free(buffer);
            return -1;
        }
        buffer = new;
        buffer_size += needed;
        size_t remaining = buffer_size - buffer_len;
        buffer_len += snprintf(buffer + buffer_len, remaining, "%s:%s\n", username, yob_str);
    }

    char *dir = strdup(path);
    if (!dir) {
        free(buffer);
        return -1;
    }
    char *last_slash = strrchr(dir, '/');
    if (last_slash) {
        *last_slash = '\0';
    }
    size_t dir_len = strlen(dir);
    if (dir_len + 20 > PATH_MAX) {
        fprintf(stderr, "Error: path too long\n");
        free(dir);
        free(buffer);
        return -1;
    }
    char *tmppath = malloc(dir_len + 20);
    if (!tmppath) {
        free(dir);
        free(buffer);
        return -1;
    }
    snprintf(tmppath, dir_len + 20, "%s/.whatmyage.XXXXXX", dir);
    free(dir);

    int fd = mkstemp(tmppath);
    if (fd < 0) {
        free(tmppath);
        free(buffer);
        return -1;
    }
    if (fchmod(fd, 0600) != 0) {
        close(fd);
        unlink(tmppath);
        free(tmppath);
        free(buffer);
        return -1;
    }
    FILE *wf = fdopen(fd, "w");
    if (!wf) {
        close(fd);
        free(buffer);
        unlink(tmppath);
        free(tmppath);
        return -1;
    }
    fputs(buffer, wf);
    fclose(wf);
    free(buffer);

    if (rename(tmppath, path) != 0) {
        unlink(tmppath);
        free(tmppath);
        return -1;
    }
    free(tmppath);

    return 0;
}

static void print_help(const char *prog) {
    printf("Usage: %s [-h|--help]", prog);
    printf(" [-s|--set YEAR [USERNAME]]");
    printf("\n\n");
    printf("Options:\n");
    printf("  -h, --help              Show this help message\n");
    printf("  -s, --set YEAR [USER]   Set year of birth (root can specify user)\n");
}

int main(int argc, char *argv[]) {
    int help_mode = 0;
    int set_mode = 0;
    char *set_value = NULL;
    char *set_username = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            help_mode = 1;
        } else if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--set") == 0) {
            set_mode = 1;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                set_value = argv[++i];
            }
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                set_username = argv[++i];
            }
        }
    }

    if (help_mode) {
        print_help(argv[0]);
        return 0;
    }

    clearenv();

    uid_t real_uid = getuid();
    struct passwd *pw = getpwuid(real_uid);
    if (!pw) {
        fprintf(stderr, "Error: Cannot determine current user\n");
        return 1;
    }

    if (set_mode) {
        if (!set_value) {
            fprintf(stderr, "Error: --set requires a year value\n");
            return 1;
        }
        if (!is_valid_yob(set_value)) {
            fprintf(stderr, "Error: year must be a valid number\n");
            return 1;
        }

        if (real_uid != 0) {
            if (!ALLOW_USER_SET) {
                fprintf(stderr, "Error: --set is disabled for non-root users\n");
                return 1;
            }
            if (set_username) {
                fprintf(stderr, "Error: only root can set other users' year\n");
                return 1;
            }
        }

        const char *target_user = set_username ? set_username : pw->pw_name;

        if (check_data_file(DATA_FILE) != 0) {
            return 1;
        }
        if (set_yob(DATA_FILE, target_user, set_value) != 0) {
            fprintf(stderr, "Error: Failed to update %s\n", DATA_FILE);
            return 1;
        }
        setuid(real_uid);
        printf("OK\n");
        return 0;
    }

    if (check_data_file(DATA_FILE) != 0) {
        return 1;
    }

    FILE *f = fopen(DATA_FILE, "r");
    if (!f) {
        printf("undefined\n");
        return 1;
    }

    setuid(real_uid);

    time_t now = time(NULL);
    struct tm *tm_now = localtime(&now);
    int current_year = tm_now->tm_year + 1900;

    char name[128];
    int birth_year;
    int result = 1;
    int age = -1;

    while (fscanf(f, "%127[^:]:%d", name, &birth_year) == 2) {
        if (strcmp(name, pw->pw_name) == 0) {
            age = current_year - birth_year;
            result = 0;
            break;
        }
    }

    fclose(f);

    if (result || age < 0) {
        printf("undefined\n");
        return 1;
    }

    for (int i = 0; i + 1 < (int)BRACKETS_SIZE && BRACKETS[i].label != NULL; i++) {
        int next_min = BRACKETS[i + 1].min_age;
        if (BRACKETS[i + 1].label == NULL || age < next_min) {
            printf("%s\n", BRACKETS[i].label);
            return 0;
        }
    }

    printf("undefined\n");
    return 1;
}
