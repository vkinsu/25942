#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "shell.h"

#define MAX_TOKENS 1024
enum token_kind { WORD, SEMI, AMP, INPUT, OUTPUT, APPEND };
struct token { enum token_kind kind; char *word; };

static int syntax(const char *message)
{
    fprintf(stderr, "Syntax error: %s\n", message);
    return -1;
}

static int special(int c)
{
    return c == ';' || c == '&' || c == '<' || c == '>' || c == '|';
}

/* Words are copied to storage; quotes/backslashes are removed there. */
static int tokenize(const char *line, char *storage, struct token *tokens, size_t *count)
{
    const char *s = line;
    char *out = storage;
    *count = 0;
    while (*s) {
        struct token token;
        while (isspace((unsigned char)*s)) ++s;
        if (!*s) break;
        if (*count == MAX_TOKENS) return syntax("too many tokens");
        token.word = NULL;
        if (special((unsigned char)*s)) {
            switch (*s++) {
            case ';': token.kind = SEMI; break;
            case '&':
                if (*s == '&') return syntax("&& is not supported");
                token.kind = AMP; break;
            case '<': token.kind = INPUT; break;
            case '>':
                token.kind = OUTPUT;
                if (*s == '>') { ++s; token.kind = APPEND; }
                break;
            default: return syntax("pipelines are added in the next shell exercise");
            }
        } else {
            token.kind = WORD;
            token.word = out;
            while (*s && !isspace((unsigned char)*s) && !special((unsigned char)*s)) {
                if (*s == '\\') {
                    ++s;
                    if (!*s) return syntax("trailing backslash");
                    *out++ = *s++;
                } else if (*s == '\'' || *s == '"') {
                    int quote = *s++;
                    while (*s && *s != quote) {
                        if (quote == '"' && *s == '\\' &&
                            (s[1] == '"' || s[1] == '\\')) ++s;
                        *out++ = *s++;
                    }
                    if (!*s) return syntax("unclosed quote");
                    ++s;
                } else *out++ = *s++;
            }
            *out++ = '\0';
        }
        tokens[(*count)++] = token;
    }
    return 0;
}

void free_parsed(struct parsed_line *parsed)
{
    free(parsed->storage);
    memset(parsed, 0, sizeof *parsed);
}

int parseline(const char *line, struct parsed_line *parsed)
{
    struct token tokens[MAX_TOKENS];
    size_t n, i;
    struct command *cmd;
    memset(parsed, 0, sizeof *parsed);
    /* One terminating NUL per word can replace a separating space/operator. */
    parsed->storage = malloc(strlen(line) + 1);
    if (!parsed->storage) { perror("malloc"); return -1; }
    if (tokenize(line, parsed->storage, tokens, &n) == -1) goto fail;
    if (n == 0) return 0;
    cmd = &parsed->cmds[0];
    for (i = 0; i < n; ++i) {
        enum token_kind kind = tokens[i].kind;
        if (kind == WORD) {
            if (cmd->argc == MAX_ARGS) { syntax("too many command arguments"); goto fail; }
            cmd->cmdargs[cmd->argc++] = tokens[i].word;
        } else if (kind == INPUT || kind == OUTPUT || kind == APPEND) {
            if (i + 1 == n || tokens[i + 1].kind != WORD) {
                syntax("redirection requires a filename"); goto fail;
            }
            if ((kind == INPUT && cmd->infile) || (kind != INPUT && cmd->outfile)) {
                syntax("duplicate redirection"); goto fail;
            }
            if (kind == INPUT) cmd->infile = tokens[++i].word;
            else { cmd->outfile = tokens[++i].word; cmd->append = kind == APPEND; }
        } else {
            if (cmd->argc == 0) { syntax("empty command"); goto fail; }
            cmd->background = kind == AMP;
            ++parsed->count;
            if (i + 1 < n) {
                if (parsed->count == MAX_JOBS) { syntax("too many commands"); goto fail; }
                cmd = &parsed->cmds[parsed->count];
            } else return 0;
        }
    }
    if (cmd->argc == 0) { syntax("redirection without a command"); goto fail; }
    ++parsed->count;
    return 0;
fail:
    free_parsed(parsed);
    return -1;
}
