#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <pwd.h>
#include <time.h>
#include <sys/stat.h>
#include <errno.h>

#ifndef DATA_FILE
#define DATA_FILE "/etc/users.age"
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

static int check_data_file(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) {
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

int main(void) {
    clearenv();

    if (check_data_file(DATA_FILE) != 0) {
        return 1;
    }

    uid_t uid = getuid();
    struct passwd *pw = getpwuid(uid);
    if (!pw) {
        printf("undefined\n");
        return 1;
    }

    FILE *f = fopen(DATA_FILE, "r");
    if (!f) {
        printf("undefined\n");
        return 1;
    }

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

    for (int i = 0; BRACKETS[i].label != NULL; i++) {
        int next_min = BRACKETS[i + 1].min_age;
        if (BRACKETS[i + 1].label == NULL || age < next_min) {
            printf("%s\n", BRACKETS[i].label);
            return 0;
        }
    }

    printf("undefined\n");
    return 1;
}
