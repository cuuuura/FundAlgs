#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>

typedef enum {
    OK = 0,
    ERR_ARGS,
    ERR_NUMBER,
    ERR_MEMORY,
    ERR_FILE_OPEN,
    ERR_FILE_READ,
    ERR_FILE_WRITE,
    ERR_SAME_FILE,
    ERR_EOF
} status_t;

static const char *status_msg(status_t s) {
    switch (s) {
        case OK:             return "success";
        case ERR_ARGS:       return "invalid arguments";
        case ERR_NUMBER:     return "invalid number in input file";
        case ERR_MEMORY:     return "memory allocation failed";
        case ERR_FILE_OPEN:  return "cannot open file";
        case ERR_FILE_READ:  return "file read error";
        case ERR_FILE_WRITE: return "file write error";
        case ERR_SAME_FILE:  return "input and output must be different files";
        case ERR_EOF:        return "end of file";
        default:             return "unknown error";
    }
}

static int digit_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

static int is_space_char(int c) {
    return (c == ' ' || c == '\t' || c == '\n' ||
            c == '\v' || c == '\f' || c == '\r');
}

static status_t same_file(const char *a, const char *b, int *out) {
    if (a == NULL || b == NULL || out == NULL) return ERR_ARGS;
    if (strcmp(a, b) == 0) {
        *out = 1;
        return OK;
    }
    struct stat sa, sb;
    if (stat(a, &sa) != 0 || stat(b, &sb) != 0) {
        *out = 0;
        return OK;
    }
    *out = (sa.st_ino != 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino);
    return OK;
}

static status_t read_token(FILE *in, char **out, size_t *out_len) {
    if (in == NULL || out == NULL || out_len == NULL) return ERR_ARGS;
    int c;
    do {
        c = fgetc(in);
    } while (c != EOF && is_space_char(c));
    if (ferror(in)) return ERR_FILE_READ;
    if (c == EOF) return ERR_EOF;

    size_t cap = 32, len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) return ERR_MEMORY;
    while (c != EOF && !is_space_char(c)) {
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
        c = fgetc(in);
    }
    if (ferror(in)) {
        free(buf);
        return ERR_FILE_READ;
    }
    buf[len] = '\0';
    *out = buf;
    *out_len = len;
    return OK;
}

static size_t skip_zeros(const char *tok, size_t len) {
    if (tok == NULL || len == 0) return 0;
    size_t i = 0;
    while (i + 1 < len && tok[i] == '0') i++;
    return i;
}

static status_t min_base(const char *tok, size_t len, int *out) {
    if (tok == NULL || out == NULL || len == 0) return ERR_ARGS;
    int max_d = 0;
    for (size_t i = 0; i < len; i++) {
        int d = digit_value(tok[i]);
        if (d < 0) return ERR_NUMBER;
        if (d > max_d) max_d = d;
    }
    *out = (max_d + 1 < 2) ? 2 : max_d + 1;
    return OK;
}

static status_t to_decimal(const char *tok, size_t len, int base, char **out) {
    if (tok == NULL || out == NULL || len == 0) return ERR_ARGS;
    if (base < 2 || base > 36) return ERR_ARGS;
    if (len > (SIZE_MAX - 2) / 2) return ERR_MEMORY;

    char *d = malloc(2 * len + 2);
    if (d == NULL) return ERR_MEMORY;
    size_t n = 1;
    d[0] = 0;

    for (size_t i = 0; i < len; i++) {
        int carry = digit_value(tok[i]);
        if (carry < 0 || carry >= base) {
            free(d);
            return ERR_NUMBER;
        }
        for (size_t j = 0; j < n; j++) {
            int cur = d[j] * base + carry;
            d[j] = (char)(cur % 10);
            carry = cur / 10;
        }
        while (carry > 0) {
            d[n++] = (char)(carry % 10);
            carry /= 10;
        }
    }

    while (n > 1 && d[n - 1] == 0) n--;
    for (size_t i = 0; i < n / 2; i++) {
        char t = d[i];
        d[i] = d[n - 1 - i];
        d[n - 1 - i] = t;
    }
    for (size_t i = 0; i < n; i++) d[i] = (char)('0' + d[i]);
    d[n] = '\0';
    *out = d;
    return OK;
}

static status_t process_file(FILE *in, FILE *out) {
    if (in == NULL || out == NULL) return ERR_ARGS;
    for (;;) {
        char *tok = NULL;
        size_t len = 0;
        status_t st = read_token(in, &tok, &len);
        if (st == ERR_EOF) return OK;
        if (st != OK) return st;

        size_t start = skip_zeros(tok, len);
        int base = 0;
        char *dec = NULL;
        st = min_base(tok + start, len - start, &base);
        if (st == OK) st = to_decimal(tok + start, len - start, base, &dec);
        if (st == OK && fprintf(out, "%s %d %s\n", tok + start, base, dec) < 0)
            st = ERR_FILE_WRITE;

        free(tok);
        free(dec);
        if (st != OK) return st;
    }
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <input> <output>\n", argv[0]);
        return ERR_ARGS;
    }
    if (argv[1][0] == '\0' || argv[2][0] == '\0') {
        fprintf(stderr, "Error: empty file path\n");
        return ERR_ARGS;
    }

    int same = 0;
    status_t st = same_file(argv[1], argv[2], &same);
    if (st == OK && same) st = ERR_SAME_FILE;
    if (st != OK) {
        fprintf(stderr, "Error: %s\n", status_msg(st));
        return st;
    }

    FILE *in = fopen(argv[1], "rb");
    if (in == NULL) {
        fprintf(stderr, "Error: cannot open input file '%s'\n", argv[1]);
        return ERR_FILE_OPEN;
    }
    FILE *out = fopen(argv[2], "wb");
    if (out == NULL) {
        fprintf(stderr, "Error: cannot open output file '%s'\n", argv[2]);
        fclose(in);
        return ERR_FILE_OPEN;
    }

    st = process_file(in, out);
    if (fclose(in) != 0 && st == OK) st = ERR_FILE_READ;
    if (fclose(out) != 0 && st == OK) st = ERR_FILE_WRITE;
    if (st != OK) fprintf(stderr, "Error: %s\n", status_msg(st));
    return st;
}