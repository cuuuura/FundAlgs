#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>

typedef enum {
    SUCCESS = 0,
    ERR_ARGS,
    ERR_FLAG,
    ERR_MEMORY,
    ERR_FILE_OPEN,
    ERR_FILE_READ,
    ERR_FILE_WRITE,
    ERR_SAME_FILE,
    ERR_EOF
} status_t;

static const char *status_msg(status_t s) {
    switch (s) {
        case SUCCESS:        return "success";
        case ERR_ARGS:       return "invalid arguments";
        case ERR_FLAG:       return "invalid flag";
        case ERR_MEMORY:     return "memory allocation failed";
        case ERR_FILE_OPEN:  return "cannot open file";
        case ERR_FILE_READ:  return "file read error";
        case ERR_FILE_WRITE: return "file write error";
        case ERR_SAME_FILE:  return "input and output must be different files";
        case ERR_EOF:        return "end of file";
        default:             return "unknown error";
    }
}

static int is_digit_char(int c) {
    return (c >= '0' && c <= '9');
}

static int is_latin_char(int c) {
    return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'));
}

static int is_space_char(int c) {
    return (c == ' ' || c == '\t' || c == '\n' ||
            c == '\v' || c == '\f' || c ==  '\r');
}

static status_t byte_to_hex(unsigned char c, char *out) {
    if (out == NULL) return ERR_ARGS;
    const char *digits = "0123456789ABCDEF";
    out[0] = digits[c >> 4];
    out[1] = digits[c & 15];
    return SUCCESS;
}

static status_t parse_flag(const char *flag, char *action, int *has_n) {
    if (flag == NULL || action == NULL || has_n == NULL) return ERR_ARGS;
    if (flag[0] != '-' && flag[0] != '/') return ERR_FLAG;
    size_t len = strlen(flag);
    char a = 0;
    int n = 0;
    if (len == 2) {
        a = flag[1];
    } else if (len == 3 && flag[1] == 'n') {
        n = 1;
        a = flag[2];
    } else {
        return ERR_FLAG;
    }
    if (a != 'd' && a != 'i' && a != 's' && a != 'a') return ERR_FLAG;
    *action = a;
    *has_n = n;
    return SUCCESS;
}

static status_t make_out_name(const char *path, char **out) {
    if (path == NULL || out == NULL || path[0] == '\0') return ERR_ARGS;
    size_t len = strlen(path);
    if (len > SIZE_MAX - 5) return ERR_MEMORY;
    size_t pos = len;
    while (pos > 0 && path[pos - 1] != '/' && path[pos - 1] != '\\') pos--;
    if (pos == len) return ERR_ARGS;
    char *res = malloc(len + 5);
    if (res == NULL) return ERR_MEMORY;
    memcpy(res, path, pos);
    memcpy(res + pos, "out_", 4);
    memcpy(res + pos + 4, path + pos, len - pos + 1);
    *out = res;
    return SUCCESS;
}

static status_t same_file(const char *a, const char *b, int *out) {
    if (a == NULL || b == NULL || out == NULL) return ERR_ARGS;
    if (strcmp(a, b) == 0) {
        *out = 1;
        return SUCCESS;
    }
    struct stat sa, sb;
    if (stat(a, &sa) != 0 || stat(b, &sb) != 0) {
        *out = 0;
        return SUCCESS;
    }
    *out = (sa.st_ino != 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino);
    return SUCCESS;
}

static status_t read_line(FILE *in, char **out, size_t *out_len) {
    if (in == NULL || out == NULL || out_len == NULL) return ERR_ARGS;
    size_t cap = 32, len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) return ERR_MEMORY;
    int c;
    while ((c = fgetc(in)) != EOF && c != '\n') {
        if (len + 1 >= cap) {
            if (cap > SIZE_MAX / 2) {
                free(buf);
                return ERR_MEMORY;
            }
            char *tmp = realloc(buf, cap * 2);
            if (tmp == NULL) {
                free(buf);
                return ERR_MEMORY;
            }
            buf = tmp;
            cap *= 2;
        }
        buf[len++] = (char)c;
    }
    if (ferror(in)) {
        free(buf);
        return ERR_FILE_READ;
    }
    if (c == EOF && len == 0) {
        free(buf);
        return ERR_EOF;
    }
    buf[len] = '\0';
    *out = buf;
    *out_len = len;
    return SUCCESS;
}

static status_t count_chars(const char *line, size_t len, int special, size_t *out) {
    if (line == NULL || out == NULL) return ERR_ARGS;
    if (special != 0 && special != 1) return ERR_ARGS;
    size_t cnt = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)line[i];
        if (special == 0) {
            if (is_latin_char(c)) cnt++;
        } else {
            if (!is_latin_char(c) && !is_digit_char(c) && !is_space_char(c)) cnt++;
        }
    }
    *out = cnt;
    return SUCCESS;
}

static status_t process_lines(FILE *in, FILE *out, int special) {
    if (in == NULL || out == NULL) return ERR_ARGS;
    for (;;) {
        char *line = NULL;
        size_t len = 0;
        status_t st = read_line(in, &line, &len);
        if (st == ERR_EOF) return SUCCESS;
        if (st != SUCCESS) return st;
        size_t cnt = 0;
        st = count_chars(line, len, special, &cnt);
        free(line);
        if (st != SUCCESS) return st;
        if (fprintf(out, "%zu\n", cnt) < 0) return ERR_FILE_WRITE;
    }
}

static status_t process_d(FILE *in, FILE *out) {
    if (in == NULL || out == NULL) return ERR_ARGS;
    int c;
    while ((c = fgetc(in)) != EOF) {
        if (is_digit_char(c)) continue;
        if (fputc(c, out) == EOF) return ERR_FILE_WRITE;
    }
    if (ferror(in)) return ERR_FILE_READ;
    return SUCCESS;
}

static status_t process_a(FILE *in, FILE *out) {
    if (in == NULL || out == NULL) return ERR_ARGS;
    char hx[2];
    int c;
    while ((c = fgetc(in)) != EOF) {
        if (is_digit_char(c)) {
            if (fputc(c, out) == EOF) return ERR_FILE_WRITE;
        } else {
            status_t st = byte_to_hex((unsigned char)c, hx);
            if (st != SUCCESS) return st;
            if (fputc(hx[0], out) == EOF) return ERR_FILE_WRITE;
            if (fputc(hx[1], out) == EOF) return ERR_FILE_WRITE;
        }
    }
    if (ferror(in)) return ERR_FILE_READ;
    return SUCCESS;
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <flag> <input> [<output>]\n", argv[0]);
        return ERR_ARGS;
    }

    char action = 0;
    int has_n = 0;
    status_t st = parse_flag(argv[1], &action, &has_n);
    if (st != SUCCESS) {
        fprintf(stderr, "Error: %s\n", status_msg(st));
        fprintf(stderr, "Flags: -d, -i, -s, -a or -nd, -ni, -ns, -na (also with '/')\n");
        return st;
    }

    const char *in_path = argv[2];
    if (in_path[0] == '\0') {
        fprintf(stderr, "Error: empty input path\n");
        return ERR_ARGS;
    }

    char *generated = NULL;
    const char *out_path = NULL;
    if (has_n) {
        if (argc != 4) {
            fprintf(stderr, "Usage: %s -n%c <input> <output>\n", argv[0], action);
            return ERR_ARGS;
        }
        out_path = argv[3];
        if (out_path[0] == '\0') {
            fprintf(stderr, "Error: empty output path\n");
            return ERR_ARGS;
        }
    } else {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s -%c <input>\n", argv[0], action);
            return ERR_ARGS;
        }
        st = make_out_name(in_path, &generated);
        if (st != SUCCESS) {
            fprintf(stderr, "Error: %s\n", status_msg(st));
            return st;
        }
        out_path = generated;
    }

    int same = 0;
    st = same_file(in_path, out_path, &same);
    if (st == SUCCESS && same) st = ERR_SAME_FILE;
    if (st != SUCCESS) {
        fprintf(stderr, "Error: %s\n", status_msg(st));
        free(generated);
        return st;
    }

    FILE *in = fopen(in_path, "rb");
    if (in == NULL) {
        fprintf(stderr, "Error: cannot open input file '%s'\n", in_path);
        free(generated);
        return ERR_FILE_OPEN;
    }
    FILE *out = fopen(out_path, "wb");
    if (out == NULL) {
        fprintf(stderr, "Error: cannot open output file '%s'\n", out_path);
        fclose(in);
        free(generated);
        return ERR_FILE_OPEN;
    }

    switch (action) {
        case 'd': st = process_d(in, out); break;
        case 'i': st = process_lines(in, out, 0); break;
        case 's': st = process_lines(in, out, 1); break;
        case 'a': st = process_a(in, out); break;
        default:  st = ERR_FLAG; break;
    }

    if (fclose(in) != 0 && st == SUCCESS) st = ERR_FILE_READ;
    if (fclose(out) != 0 && st == SUCCESS) st = ERR_FILE_WRITE;
    free(generated);

    if (st != SUCCESS) fprintf(stderr, "Error: %s\n", status_msg(st));
    return st;
}