#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdint.h>

typedef enum {
    SUCCESS = 0,
    ERR_NULL,
    ERR_MEMORY,
    ERR_VALUE,
    ERR_BASE,
    ERR_OVERFLOW,
    ERR_EOF
} status_t;

enum {
    BASE_MIN = 2,
    BASE_MAX = 36,
    OUT_BASES = 4
};

static const char *status_text(status_t st) {
    switch (st) {
        case SUCCESS:      return "успешно";
        case ERR_NULL:     return "пустой указатель";
        case ERR_MEMORY:   return "не хватает памяти";
        case ERR_VALUE:    return "некорректное значение";
        case ERR_BASE:     return "основание должно быть целым числом от 2 до 36";
        case ERR_OVERFLOW: return "переполнение";
        case ERR_EOF:      return "ввод закончился";
        default:           return "неизвестная ошибка";
    }
}

static status_t read_line(FILE *in, char **out) {
    if (in == NULL || out == NULL) return ERR_NULL;
    if (*out != NULL) return ERR_VALUE;

    size_t cap = 32, len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) return ERR_MEMORY;

    int c;
    while ((c = fgetc(in)) != EOF && c != '\n') {
        if (len + 1 >= cap) {
            if (cap > SIZE_MAX / 2) { free(buf); return ERR_MEMORY; }
            char *nb = realloc(buf, cap * 2);
            if (nb == NULL) { free(buf); return ERR_MEMORY; }
            buf = nb;
            cap *= 2;
        }
        buf[len++] = (char)c;
    }
    if (ferror(in)) { free(buf); return ERR_VALUE; }
    if (c == EOF && len == 0) { free(buf); return ERR_EOF; }

    while (len > 0 && (buf[len-1] == ' ' || buf[len-1] == '\t' || buf[len-1] == '\r')) len--;
    buf[len] = '\0';
    *out = buf;
    return SUCCESS;
}

static int digit_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

static status_t parse_number(const char *s, int base, long long *out) {
    if (s == NULL || out == NULL) return ERR_NULL;
    if (base < BASE_MIN || base > BASE_MAX) return ERR_BASE;

    int negative = (s[0] == '-');
    if (s[0] == '-' || s[0] == '+') s++;
    if (*s == '\0') return ERR_VALUE;

    unsigned long long value = 0;
    for (; *s != '\0'; s++) {
        int digit = digit_value(*s);
        if (digit < 0 || digit >= base) return ERR_VALUE;
        if (value > ((unsigned long long)LLONG_MAX - (unsigned long long)digit) / (unsigned long long)base)
            return ERR_OVERFLOW;
        value = value * (unsigned long long)base + (unsigned long long)digit;
    }
    *out = negative ? -(long long)value : (long long)value;
    return SUCCESS;
}

static status_t format_number(long long value, int base, char **out) {
    if (out == NULL) return ERR_NULL;
    if (*out != NULL) return ERR_VALUE;
    if (base < BASE_MIN || base > BASE_MAX) return ERR_BASE;

    char tmp[70];
    size_t pos = sizeof tmp;
    tmp[--pos] = '\0';

    unsigned long long magnitude = (value < 0) ? (unsigned long long)(-value)
                                               : (unsigned long long)value;
    if (magnitude == 0) tmp[--pos] = '0';
    while (magnitude > 0) {
        unsigned int digit = (unsigned int)(magnitude % (unsigned long long)base);
        tmp[--pos] = (char)(digit < 10 ? '0' + digit : 'A' + (digit - 10));
        magnitude /= (unsigned long long)base;
    }
    if (value < 0) tmp[--pos] = '-';

    size_t len = strlen(tmp + pos);
    char *buf = malloc(len + 1);
    if (buf == NULL) return ERR_MEMORY;
    memcpy(buf, tmp + pos, len + 1);
    *out = buf;
    return SUCCESS;
}

static status_t checked_add(long long a, long long b, long long *out) {
    if (out == NULL) return ERR_NULL;
    if (b > 0 && a > LLONG_MAX - b) return ERR_OVERFLOW;
    if (b < 0 && a < -LLONG_MAX - b) return ERR_OVERFLOW;
    *out = a + b;
    return SUCCESS;
}

static long long absolute(long long v) {
    return (v < 0) ? -v : v;
}

typedef struct {
    size_t count;
    long long max_abs;
    long long sum;
    int sum_overflow;
} Result;

static status_t result_add(Result *r, long long value) {
    if (r == NULL) return ERR_NULL;
    if (r->count == 0 || absolute(value) > absolute(r->max_abs)) r->max_abs = value;
    r->count++;
    if (!r->sum_overflow && checked_add(r->sum, value, &r->sum) != SUCCESS) r->sum_overflow = 1;
    return SUCCESS;
}

static status_t ask_base(FILE *in, int *base) {
    if (in == NULL || base == NULL) return ERR_NULL;

    for (;;) {
        printf("Введите основание системы счисления (2..36): ");
        fflush(stdout);

        char *line = NULL;
        status_t st = read_line(in, &line);
        if (st != SUCCESS) {
            free(line);
            return st;
        }

        size_t len = strlen(line);
        int valid = (len > 0 && len <= 2);
        int value = 0;
        for (size_t i = 0; valid && i < len; i++) {
            if (line[i] < '0' || line[i] > '9') valid = 0;
            else value = value * 10 + (line[i] - '0');
        }
        free(line);

        if (valid && value >= BASE_MIN && value <= BASE_MAX) {
            *base = value;
            return SUCCESS;
        }
        printf("Ошибка: %s\n", status_text(ERR_BASE));
    }
}

static status_t read_numbers(FILE *in, int base, Result *result) {
    if (in == NULL || result == NULL) return ERR_NULL;

    printf("Вводите числа по одному в строке (цифры больше 9 — прописные буквы), окончание — Stop\n");

    status_t st = SUCCESS;
    int reading = 1;
    while (reading && st == SUCCESS) {
        printf("> ");
        fflush(stdout);

        char *line = NULL;
        st = read_line(in, &line);
        if (st == ERR_EOF) {
            printf("\nВвод закончился без Stop, используем введённые числа\n");
            st = SUCCESS;
            reading = 0;
        } else if (st == SUCCESS) {
            const char *s = line;
            while (*s == ' ' || *s == '\t') s++;
            if (strcmp(s, "Stop") == 0) {
                reading = 0;
            } else if (*s != '\0') {
                long long value = 0;
                status_t parse_st = parse_number(s, base, &value);
                if (parse_st == SUCCESS) {
                    st = result_add(result, value);
                } else if (parse_st == ERR_OVERFLOW) {
                    printf("Ошибка: число слишком велико, оно не учтено\n");
                } else {
                    printf("Ошибка: '%s' не является числом в системе с основанием %d\n", s, base);
                }
            }
        }
        free(line);
    }
    return st;
}

static status_t print_number(const char *title, long long value, int base) {
    if (title == NULL) return ERR_NULL;

    const int bases[OUT_BASES] = {9, 18, 27, 36};

    char *text = NULL;
    status_t st = format_number(value, base, &text);
    if (st == SUCCESS) printf("%s: %s (основание %d)\n", title, text, base);
    free(text);
    text = NULL;

    for (int i = 0; i < OUT_BASES && st == SUCCESS; i++) {
        st = format_number(value, bases[i], &text);
        if (st == SUCCESS) printf("    основание %2d: %s\n", bases[i], text);
        free(text);
        text = NULL;
    }
    return st;
}

int main(void) {
    int base = 0;
    status_t st = ask_base(stdin, &base);
    if (st != SUCCESS) {
        fprintf(stderr, "\nОшибка: %s\n", status_text(st));
        return 1;
    }

    Result result = {0, 0, 0, 0};
    st = read_numbers(stdin, base, &result);
    if (st != SUCCESS) {
        fprintf(stderr, "Ошибка: %s\n", status_text(st));
        return 1;
    }

    if (result.count == 0) {
        printf("Числа не введены\n");
        return 0;
    }

    printf("\nВведено чисел: %zu\n", result.count);
    st = print_number("Максимальное по модулю", result.max_abs, base);
    if (st == SUCCESS) {
        if (result.sum_overflow) printf("Сумма: не помещается в long long, вывод невозможен\n");
        else st = print_number("Сумма", result.sum, base);
    }
    if (st != SUCCESS) {
        fprintf(stderr, "Ошибка: %s\n", status_text(st));
        return 1;
    }
    return 0;
}