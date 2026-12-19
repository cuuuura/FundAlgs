#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/stat.h>

typedef enum {
    SUCCESS = 0,
    ERR_NULL,
    ERR_MEMORY,
    ERR_VALUE,
    ERR_EOF,
    ERR_OPEN,
    ERR_READ,
    ERR_WRITE,
    ERR_SAME_FILE
} status_t;

static const char *status_text(status_t st) {
    switch (st) {
        case SUCCESS:       return "успешно";
        case ERR_NULL:      return "пустой указатель";
        case ERR_MEMORY:    return "не хватает памяти";
        case ERR_VALUE:     return "некорректное значение";
        case ERR_EOF:       return "конец файла";
        case ERR_OPEN:      return "не удалось открыть файл";
        case ERR_READ:      return "ошибка чтения файла";
        case ERR_WRITE:     return "ошибка записи в файл";
        case ERR_SAME_FILE: return "выходной файл совпадает с входным";
        default:            return "неизвестная ошибка";
    }
}

static int is_space_char(int c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

// чтение

static status_t read_token(FILE *in, char **out) {
    if (in == NULL || out == NULL) return ERR_NULL;
    if (*out != NULL) return ERR_VALUE;

    int c = fgetc(in);
    while (c != EOF && is_space_char(c)) c = fgetc(in);
    if (c == EOF) return ferror(in) ? ERR_READ : ERR_EOF;

    size_t cap = 16, len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) return ERR_MEMORY;
    while (c != EOF && !is_space_char(c)) {
        if (c == '\0') {                           
            free(buf);
            return ERR_VALUE;
        }
        if (len + 1 >= cap) {
            if (cap > SIZE_MAX / 2) { free(buf); return ERR_MEMORY; }
            char *nb = realloc(buf, cap * 2);
            if (nb == NULL) { free(buf); return ERR_MEMORY; }
            buf = nb;
            cap *= 2;
        }
        buf[len++] = (char)c;
        c = fgetc(in);
    }
    if (c == EOF && ferror(in)) { free(buf); return ERR_READ; }
    buf[len] = '\0';
    *out = buf;
    return SUCCESS;
}

// запись
static status_t write_digits_base(FILE *out, unsigned int value, unsigned int base) {
    if (out == NULL || base < 2 || base > 10) return ERR_VALUE;
    if (value >= base) {
        status_t st = write_digits_base(out, value / base, base);
        if (st != SUCCESS) return st;
    }
    return (fputc((int)('0' + value % base), out) == EOF) ? ERR_WRITE : SUCCESS;
}

static status_t write_transformed_token(FILE *out, const char *token, size_t index) {
    if (out == NULL || token == NULL) return ERR_NULL;
    if (index == 0) return ERR_VALUE;

    int lower = (index % 10 == 0) || (index % 2 == 0);        
    unsigned int code_base = 0;                               
    if (index % 10 == 0) code_base = 4;
    else if (index % 5 == 0) code_base = 8;

    for (const char *p = token; *p != '\0'; p++) {
        char c = *p;
        if (lower && c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (code_base == 0) {
            if (fputc((unsigned char)c, out) == EOF) return ERR_WRITE;
        } else {
            status_t st = write_digits_base(out, (unsigned char)c, code_base);
            if (st != SUCCESS) return st;
        }
    }
    return SUCCESS;
}

static status_t merge_alternating(FILE *f1, FILE *f2, FILE *out) {
    if (f1 == NULL || f2 == NULL || out == NULL) return ERR_NULL;

    int done1 = 0, done2 = 0;
    int turn_first = 1;      
    size_t index = 0;        
    status_t st = SUCCESS;

    while (st == SUCCESS && (!done1 || !done2)) {
        int use_first = turn_first;
        if (use_first && done1) use_first = 0;
        if (!use_first && done2) use_first = 1;

        char *token = NULL;
        st = read_token(use_first ? f1 : f2, &token);
        if (st == ERR_EOF) {
            if (use_first) done1 = 1;
            else done2 = 1;
            st = SUCCESS;
        } else if (st == SUCCESS) {
            index++;
            if (index > 1 && fputc(' ', out) == EOF) st = ERR_WRITE;
            if (st == SUCCESS && fputs(token, out) == EOF) st = ERR_WRITE;
            if (st == SUCCESS) turn_first = !turn_first;
        }
        free(token);
    }

    if (st == SUCCESS && index > 0 && fputc('\n', out) == EOF) st = ERR_WRITE;
    return st;
}

static status_t transform_tokens(FILE *in, FILE *out) {
    if (in == NULL || out == NULL) return ERR_NULL;

    size_t index = 0;
    status_t st = SUCCESS;
    int reading = 1;

    while (reading && st == SUCCESS) {
        char *token = NULL;
        st = read_token(in, &token);
        if (st == ERR_EOF) {
            st = SUCCESS;
            reading = 0;
        } else if (st == SUCCESS) {
            index++;
            if (index > 1 && fputc(' ', out) == EOF) st = ERR_WRITE;
            if (st == SUCCESS) st = write_transformed_token(out, token, index);
        }
        free(token);
    }

    if (st == SUCCESS && index > 0 && fputc('\n', out) == EOF) st = ERR_WRITE;
    return st;
}

static status_t check_same_file(const char *in_path, const char *out_path) {
    if (in_path == NULL || out_path == NULL) return ERR_NULL;

    struct stat s_in, s_out;
    if (stat(in_path, &s_in) != 0) return ERR_OPEN;
    if (stat(out_path, &s_out) != 0) return SUCCESS;        // выходного файла ещё нет
    if (s_in.st_ino == s_out.st_ino && s_in.st_dev == s_out.st_dev) return ERR_SAME_FILE;
    return SUCCESS;
}

static status_t parse_flag(const char *arg, char *letter) {
    if (arg == NULL || letter == NULL) return ERR_NULL;
    if ((arg[0] != '-' && arg[0] != '/') || arg[1] == '\0' || arg[2] != '\0') return ERR_VALUE;
    *letter = arg[1];
    return SUCCESS;
}

static void print_usage(const char *program) {
    fprintf(stderr,
        "Использование:\n"
        "  %s -r <файл1> <файл2> <выходной_файл>\n"
        "  %s -a <файл> <выходной_файл>\n"
        "(флаг может начинаться и с '/': /r, /a)\n", program, program);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return ERR_VALUE;
    }

    char flag = '\0';
    if (parse_flag(argv[1], &flag) != SUCCESS || (flag != 'r' && flag != 'a')) {
        fprintf(stderr, "Ошибка: неизвестный флаг '%s'\n", argv[1]);
        print_usage(argv[0]);
        return ERR_VALUE;
    }

    int expected = (flag == 'r') ? 5 : 4;
    if (argc != expected) {
        fprintf(stderr, "Ошибка: для флага %s нужно путей к файлам: %d, передано: %d\n",
                argv[1], expected - 2, argc - 2);
        print_usage(argv[0]);
        return ERR_VALUE;
    }

    for (int i = 2; i < argc; i++) {
        if (argv[i][0] == '\0') {
            fprintf(stderr, "Ошибка: путь к файлу не должен быть пустым\n");
            return ERR_VALUE;
        }
    }

    const char *out_path = argv[argc - 1];
    for (int i = 2; i < argc - 1; i++) {
        status_t st = check_same_file(argv[i], out_path);
        if (st != SUCCESS) {
            fprintf(stderr, "Ошибка: %s ('%s')\n", status_text(st), argv[i]);
            return st;
        }
    }

    FILE *in1 = fopen(argv[2], "rb");
    if (in1 == NULL) {
        fprintf(stderr, "Ошибка: не удалось открыть файл '%s'\n", argv[2]);
        return ERR_OPEN;
    }

    FILE *in2 = NULL;
    if (flag == 'r') {
        in2 = fopen(argv[3], "rb");
        if (in2 == NULL) {
            fprintf(stderr, "Ошибка: не удалось открыть файл '%s'\n", argv[3]);
            fclose(in1);
            return ERR_OPEN;
        }
    }

    FILE *out = fopen(out_path, "wb");
    if (out == NULL) {
        fprintf(stderr, "Ошибка: не удалось создать файл '%s'\n", out_path);
        fclose(in1);
        if (in2 != NULL) fclose(in2);
        return ERR_OPEN;
    }

    status_t st = (flag == 'r') ? merge_alternating(in1, in2, out) : transform_tokens(in1, out);

    fclose(in1);
    if (in2 != NULL) fclose(in2);
    if (fclose(out) != 0 && st == SUCCESS) st = ERR_WRITE;

    if (st != SUCCESS) {
        fprintf(stderr, "Ошибка: %s\n", status_text(st));
        return st;
    }
    return SUCCESS;
}