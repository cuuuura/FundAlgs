#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>

typedef enum {
    SUCCESS = 0,
    ERR_NULL,
    ERR_MEMORY,
    ERR_VALUE
} status_t;

enum {
    ARRAY_SIZE = 15,
    SIZE_LO = 10,
    SIZE_HI = 10000,
    VALUE_LO = -1000,
    VALUE_HI = 1000,
    SHOWN = 10
};

static const char *status_text(status_t st) {
    switch (st) {
        case SUCCESS:    return "успешно";
        case ERR_NULL:   return "пустой указатель";
        case ERR_MEMORY: return "не хватает памяти";
        case ERR_VALUE:  return "некорректное значение";
        default:         return "неизвестная ошибка";
    }
}

static status_t parse_int(const char *s, int *out) {
    if (s == NULL || out == NULL) return ERR_NULL;

    int negative = 0;
    if (*s == '+' || *s == '-') {
        negative = (*s == '-');
        s++;
    }
    if (*s == '\0') return ERR_VALUE;

    long long limit = negative ? (long long)INT_MAX + 1 : (long long)INT_MAX;
    long long v = 0;
    for (; *s != '\0'; s++) {
        if (*s < '0' || *s > '9') return ERR_VALUE;
        v = v * 10 + (*s - '0');
        if (v > limit) return ERR_VALUE;
    }
    *out = (int)(negative ? -v : v);
    return SUCCESS;
}

static status_t random_in_range(int lo, int hi, int *out) {
    if (out == NULL) return ERR_NULL;
    if (lo > hi) return ERR_VALUE;

    *out = lo + (int)(rand() % ((long long)hi - lo + 1));
    return SUCCESS;
}

static status_t fill_random(int *arr, size_t n, int lo, int hi) {
    if (arr == NULL) return ERR_NULL;
    if (lo > hi) return ERR_VALUE;

    for (size_t i = 0; i < n; i++) {
        status_t st = random_in_range(lo, hi, &arr[i]);
        if (st != SUCCESS) return st;
    }
    return SUCCESS;
}

static status_t swap_min_max(int *arr, size_t n, size_t *min_index, size_t *max_index) {
    if (arr == NULL || min_index == NULL || max_index == NULL) return ERR_NULL;
    if (n == 0) return ERR_VALUE;

    size_t imin = 0, imax = 0;
    for (size_t i = 1; i < n; i++) {
        if (arr[i] < arr[imin]) imin = i;
        if (arr[i] > arr[imax]) imax = i;
    }

    int tmp = arr[imin];
    arr[imin] = arr[imax];
    arr[imax] = tmp;

    *min_index = imin;
    *max_index = imax;
    return SUCCESS;
}

static int compare_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y);
}

static status_t array_create_random(int **out, size_t *size) {
    if (out == NULL || size == NULL) return ERR_NULL;
    if (*out != NULL) return ERR_VALUE;

    int n = 0;
    status_t st = random_in_range(SIZE_LO, SIZE_HI, &n);
    if (st != SUCCESS) return st;

    int *arr = malloc((size_t)n * sizeof *arr);
    if (arr == NULL) return ERR_MEMORY;

    st = fill_random(arr, (size_t)n, VALUE_LO, VALUE_HI);
    if (st != SUCCESS) {
        free(arr);
        return st;
    }
    *out = arr;
    *size = (size_t)n;
    return SUCCESS;
}

static status_t nearest_in_sorted(const int *sorted, size_t n, int x, int *out) {
    if (sorted == NULL || out == NULL) return ERR_NULL;
    if (n == 0) return ERR_VALUE;

    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (sorted[mid] < x) lo = mid + 1;
        else hi = mid;
    }

    if (lo == n) {
        *out = sorted[n - 1];
    } else if (lo == 0) {
        *out = sorted[0];
    } else {
        long long below = (long long)x - sorted[lo - 1];
        long long above = (long long)sorted[lo] - x;
        *out = (below <= above) ? sorted[lo - 1] : sorted[lo];
    }
    return SUCCESS;
}

static status_t build_sum_array(const int *a, size_t na, const int *b, size_t nb, int *c) {
    if (a == NULL || b == NULL || c == NULL) return ERR_NULL;
    if (na == 0 || nb == 0) return ERR_VALUE;

    int *sorted = malloc(nb * sizeof *sorted);
    if (sorted == NULL) return ERR_MEMORY;
    memcpy(sorted, b, nb * sizeof *sorted);
    qsort(sorted, nb, sizeof *sorted, compare_int);

    status_t st = SUCCESS;
    for (size_t i = 0; i < na && st == SUCCESS; i++) {
        int closest = 0;
        st = nearest_in_sorted(sorted, nb, a[i], &closest);
        if (st == SUCCESS) c[i] = a[i] + closest;
    }

    free(sorted);
    return st;
}

static void print_array(const char *name, const int *arr, size_t n, size_t shown) {
    printf("%s (%zu эл.):", name, n);
    for (size_t i = 0; i < n && i < shown; i++) printf(" %d", arr[i]);
    if (n > shown) printf(" ...");
    printf("\n");
}

int main(int argc, char *argv[]) {
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "Использование: %s <a> <b> [seed]\n", argv[0]);
        return ERR_VALUE;
    }

    int a = 0, b = 0;
    if (parse_int(argv[1], &a) != SUCCESS || parse_int(argv[2], &b) != SUCCESS) {
        fprintf(stderr, "Ошибка: a и b должны быть целыми числами типа int\n");
        return ERR_VALUE;
    }
    if (a > b) {
        fprintf(stderr, "Ошибка: должно быть a <= b\n");
        return ERR_VALUE;
    }

    unsigned int seed = 1000    ;
    if (argc == 4) {
        int s = 0;
        if (parse_int(argv[3], &s) != SUCCESS || s < 0) {
            fprintf(stderr, "Ошибка: seed — неотрицательное целое число\n");
            return ERR_VALUE;
        }
        seed = (unsigned int)s;
    }
    srand(seed);
    printf("seed = %u\n", seed);

    int arr[ARRAY_SIZE];
    size_t imin = 0, imax = 0;

    status_t st = fill_random(arr, ARRAY_SIZE, a, b);
    if (st != SUCCESS) {
        fprintf(stderr, "Ошибка: %s\n", status_text(st));
        return st;
    }

    printf("\nПункт 1. Диапазон [%d..%d]\n", a, b);
    print_array("до   ", arr, ARRAY_SIZE, ARRAY_SIZE);

    st = swap_min_max(arr, ARRAY_SIZE, &imin, &imax);
    if (st != SUCCESS) {
        fprintf(stderr, "Ошибка: %s\n", status_text(st));
        return st;
    }
    printf("наименьший был на позиции %zu, наибольший — на позиции %zu\n", imin, imax);
    print_array("после", arr, ARRAY_SIZE, ARRAY_SIZE);

    int *arr_a = NULL, *arr_b = NULL, *arr_c = NULL;
    size_t na = 0, nb = 0;

    st = array_create_random(&arr_a, &na);
    if (st == SUCCESS) st = array_create_random(&arr_b, &nb);
    if (st == SUCCESS) {
        arr_c = malloc(na * sizeof *arr_c);
        if (arr_c == NULL) st = ERR_MEMORY;
    }
    if (st == SUCCESS) st = build_sum_array(arr_a, na, arr_b, nb, arr_c);

    if (st == SUCCESS) {
        printf("\nПункт 2. Размеры: |A| = %zu, |B| = %zu, |C| = %zu\n", na, nb, na);
        print_array("A", arr_a, na, SHOWN);
        print_array("B", arr_b, nb, SHOWN);
        print_array("C", arr_c, na, SHOWN);
    } else {
        fprintf(stderr, "Ошибка: %s\n", status_text(st));
    }

    free(arr_a);
    free(arr_b);
    free(arr_c);
    return st;
}