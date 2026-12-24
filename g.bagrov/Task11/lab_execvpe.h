#ifndef LAB_EXECVPE_H
#define LAB_EXECVPE_H

/* A distinct name avoids clashes with platforms providing native execvpe(). */
int lab_execvpe(const char *file, char *const argv[], char *const envp[]);

#endif
