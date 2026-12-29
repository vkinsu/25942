#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <libgen.h>
#include <string.h>

void print_file_info(const char *path) {
    struct stat st;
    
    if (stat(path, &st) == -1) {
        perror(path);
        return;
    }
    
    char file_type;
    if (S_ISDIR(st.st_mode)) {
        file_type = 'd';
    } else if (S_ISREG(st.st_mode)) {
        file_type = '-';
    } else {
        file_type = '?';
    }
    
    char permissions[11];
    permissions[0] = file_type;
    
    permissions[1] = (st.st_mode & S_IRUSR) ? 'r' : '-';
    permissions[2] = (st.st_mode & S_IWUSR) ? 'w' : '-';
    permissions[3] = (st.st_mode & S_IXUSR) ? 'x' : '-';
    
    permissions[4] = (st.st_mode & S_IRGRP) ? 'r' : '-';
    permissions[5] = (st.st_mode & S_IWGRP) ? 'w' : '-';
    permissions[6] = (st.st_mode & S_IXGRP) ? 'x' : '-';
    
    permissions[7] = (st.st_mode & S_IROTH) ? 'r' : '-';
    permissions[8] = (st.st_mode & S_IWOTH) ? 'w' : '-';
    permissions[9] = (st.st_mode & S_IXOTH) ? 'x' : '-';
    permissions[10] = '\0';
    
    int nlinks = st.st_nlink;
    
    struct passwd *pwd = getpwuid(st.st_uid);
    char owner[256];
    if (pwd != NULL) {
        strncpy(owner, pwd->pw_name, sizeof(owner) - 1);
        owner[sizeof(owner) - 1] = '\0';
    } else {
        snprintf(owner, sizeof(owner), "%d", st.st_uid);
    }
    
    struct group *grp = getgrgid(st.st_gid);
    char group[256];
    if (grp != NULL) {
        strncpy(group, grp->gr_name, sizeof(group) - 1);
        group[sizeof(group) - 1] = '\0';
    } else {
        snprintf(group, sizeof(group), "%d", st.st_gid);
    }
    
    char size_str[32] = "";
    if (S_ISREG(st.st_mode)) {
        snprintf(size_str, sizeof(size_str), "%lld", st.st_size);
    }
    
    struct tm *tm_info = localtime(&st.st_mtime);
    char date_str[64];
    strftime(date_str, sizeof(date_str), "%b %d %H:%M", tm_info);
    
    char *filename = strrchr(path, '/');
    if (filename != NULL) {
        filename++; 
    } else {
        filename = (char *)path;
    }
    
    printf("%s %3d %-10s %-10s %8s %12s %s\n",
           permissions, nlinks, owner, group, size_str, date_str, filename);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Использование: %s <файл1> [файл2] ...\n", argv[0]);
        return 1;
    }
    
    for (int i = 1; i < argc; i++) {
        print_file_info(argv[i]);
    }
    
    return 0;
}