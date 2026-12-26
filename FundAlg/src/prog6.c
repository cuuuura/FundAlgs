#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
// 6

typedef enum {
    SUCCESS = 0,
    ERR_NULL,
    ERR_MEMORY,
    ERR_VALUE,          
    ERR_OVERFLOW,       
    ERR_NO_ROOT        
} status_t;

enum {
    BASE_MIN = 2,
    BASE_MAX = 36
};

typedef double (*func_t)(double);

static const char *status_text(status_t st) {
    switch (st) {
        case SUCCESS:      return "успешно";
        case ERR_NULL:     return "пустой указатель";
        case ERR_MEMORY:   return "не хватает памяти";
        case ERR_VALUE:    return "некорректные аргументы";
        case ERR_OVERFLOW: return "результат не определён или не помещается в double";
        case ERR_NO_ROOT:  return "на концах отрезка нет смены знака";
        default:           return "неизвестная ошибка";
    }
}

static double pi_value(void) {
    return acos(-1.0);
}

// 6.1. Выпуклость многоугольника
static status_t check_convex(const double *pts, size_t n, double eps, int *result) {
    if (pts == NULL || result == NULL) return ERR_NULL;
    if (n < 3 || !isfinite(eps) || eps <= 0.0) return ERR_VALUE;

    size_t left_turns = 0, right_turns = 0;
    int u_turn = 0;                            
    double total = 0.0;

    for (size_t i = 0; i < n; i++) {
        const double *a = pts + 2 * i;
        const double *b = pts + 2 * ((i + 1) % n);
        const double *c = pts + 2 * ((i + 2) % n);
        double ux = b[0] - a[0], uy = b[1] - a[1];
        double vx = c[0] - b[0], vy = c[1] - b[1];
        if (hypot(ux, uy) <= eps || hypot(vx, vy) <= eps) return ERR_VALUE;

        double angle = atan2(ux * vy - uy * vx, ux * vx + uy * vy);
        if (fabs(angle) <= eps) {
        } else if (fabs(fabs(angle) - pi_value()) <= eps) {
            u_turn = 1;
        } else if (angle > 0.0) {
            left_turns++;
        } else {
            right_turns++;
        }
        total += angle;
    }

    int one_turn = (fabs(fabs(total) - 2.0 * pi_value()) <= eps * (double)n);
    *result = (!u_turn && (left_turns == 0 || right_turns == 0) && one_turn);
    return SUCCESS;
}

static status_t polygon_is_convex(int *result, double eps, int vertex_count, ...) {
    if (result == NULL) return ERR_NULL;
    if (vertex_count < 3) return ERR_VALUE;

    size_t n = (size_t)vertex_count;
    if (n > SIZE_MAX / (2 * sizeof(double))) return ERR_MEMORY;
    double *pts = malloc(2 * n * sizeof *pts);
    if (pts == NULL) return ERR_MEMORY;

    va_list args;
    va_start(args, vertex_count);
    int finite = 1;
    for (size_t i = 0; i < 2 * n; i++) {
        pts[i] = va_arg(args, double);
        if (!isfinite(pts[i])) finite = 0;
    }
    va_end(args);

    status_t st = finite ? check_convex(pts, n, eps, result) : ERR_VALUE;
    free(pts);
    return st;
}

// 6.2. Значение многочлена
static status_t polynomial_value(double *result, double x, int degree, ...) {
    if (result == NULL) return ERR_NULL;
    if (degree < 0 || !isfinite(x)) return ERR_VALUE;

    va_list args;
    va_start(args, degree);
    double value = 0.0;
    int valid = 1;
    for (int i = 0; i <= degree; i++) {
        double coefficient = va_arg(args, double);
        if (!isfinite(coefficient)) valid = 0;
        value = value * x + coefficient;             
    }
    va_end(args);

    if (!valid) return ERR_VALUE;
    if (!isfinite(value)) return ERR_OVERFLOW;
    *result = value;
    return SUCCESS;
}

// 6.3. Числа Капрекара
static status_t parse_in_base(const char *s, int base, unsigned long long *value) {
    if (s == NULL || value == NULL) return ERR_NULL;
    if (base < BASE_MIN || base > BASE_MAX) return ERR_VALUE;
    if (*s == '\0') return ERR_VALUE;

    unsigned long long v = 0;
    for (; *s != '\0'; s++) {
        int digit;
        if (*s >= '0' && *s <= '9') digit = *s - '0';
        else if (*s >= 'a' && *s <= 'z') digit = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'Z') digit = *s - 'A' + 10;
        else return ERR_VALUE;
        if (digit >= base) return ERR_VALUE;
        v = v * (unsigned long long)base + (unsigned long long)digit;
        if (v > UINT32_MAX) return ERR_OVERFLOW;
    }
    *value = v;
    return SUCCESS;
}

// X — число Капрекара в системе base, если X*X = A*base^k + B, где 0 < B < base^k и A + B = X
static status_t is_kaprekar(unsigned long long x, unsigned int base, int *result) {
    if (result == NULL) return ERR_NULL;
    if (base < BASE_MIN || base > BASE_MAX || x > UINT32_MAX) return ERR_VALUE;

    unsigned long long square = x * x;
    unsigned long long power = base;
    *result = 0;
    while (1) {
        unsigned long long left = square / power;
        unsigned long long right = square % power;
        if (right > 0 && left + right == x) { *result = 1; return SUCCESS; }
        if (power > square) break;                  // дальше левая часть всегда нуль
        if (power > ULLONG_MAX / base) break;
        power *= base;
    }
    return SUCCESS;
}

// основание base, количество строк count, буфер found на count указателей, счётчик найденных,
// затем count строк (const char *) — неотрицательные целые в системе base
static status_t find_kaprekar(int base, size_t count, const char **found, size_t *found_count, ...) {
    if (found == NULL || found_count == NULL) return ERR_NULL;
    if (base < BASE_MIN || base > BASE_MAX) return ERR_VALUE;
    *found_count = 0;

    size_t k = 0;
    status_t st = SUCCESS;
    va_list args;
    va_start(args, found_count);
    for (size_t i = 0; i < count && st == SUCCESS; i++) {
        const char *s = va_arg(args, const char *);
        unsigned long long x = 0;
        int yes = 0;
        st = parse_in_base(s, base, &x);
        if (st == SUCCESS) st = is_kaprekar(x, (unsigned int)base, &yes);
        if (st == SUCCESS && yes) found[k++] = s;
    }
    va_end(args);

    if (st == SUCCESS) *found_count = k;
    return st;
}

// 6.4. Среднее геометрическое

// eps, количество count (последний обязательный параметр), затем count неотрицательных double
static status_t geometric_mean(double *result, double eps, int count, ...) {
    if (result == NULL) return ERR_NULL;
    if (count <= 0 || !isfinite(eps) || eps <= 0.0) return ERR_VALUE;

    va_list args;
    va_start(args, count);
    double log_sum = 0.0;
    int zero_found = 0, valid = 1;
    for (int i = 0; i < count; i++) {
        double x = va_arg(args, double);
        if (!isfinite(x) || x < -eps) valid = 0;
        else if (fabs(x) <= eps) zero_found = 1;
        else log_sum += log(x);                     // через логарифмы: произведение переполнилось бы
    }
    va_end(args);

    if (!valid) return ERR_VALUE;
    double mean = zero_found ? 0.0 : exp(log_sum / (double)count);
    if (!isfinite(mean)) return ERR_OVERFLOW;
    *result = mean;
    return SUCCESS;
}

// 6.5. Быстрое возведение в степень

// x^n = (x^(n/2))^2, при нечётном n ещё умножаем на x; рекурсия, O(log n)
static status_t power_recursive(double base, unsigned long long exp, double *result) {
    if (result == NULL) return ERR_NULL;
    if (exp == 0) { *result = 1.0; return SUCCESS; }

    double half = 0.0;
    status_t st = power_recursive(base, exp / 2, &half);
    if (st != SUCCESS) return st;

    double value = half * half;
    if (exp % 2 == 1) value *= base;
    if (!isfinite(value)) return ERR_OVERFLOW;
    *result = value;
    return SUCCESS;
}

// целая степень, в том числе отрицательная; eps — порог, ниже которого base считается нулём
static status_t power_fast(double *result, double base, long long exp, double eps) {
    if (result == NULL) return ERR_NULL;
    if (!isfinite(base) || !isfinite(eps) || eps <= 0.0) return ERR_VALUE;

    if (fabs(base) <= eps) {
        if (exp <= 0) return ERR_VALUE;             // 0^0 не определён, 0 в отрицательной — деление на нуль
        *result = 0.0;
        return SUCCESS;
    }
    // модуль показателя безопасно и для LLONG_MIN
    unsigned long long n = (exp < 0) ? 0ULL - (unsigned long long)exp : (unsigned long long)exp;
    // x^(-n) = (1/x)^n: не получается ложного переполнения там, где результат ещё представим
    double factor = (exp < 0) ? 1.0 / base : base;
    if (!isfinite(factor)) return ERR_OVERFLOW;

    double value = 0.0;
    status_t st = power_recursive(factor, n, &value);
    if (st != SUCCESS) return st;
    *result = value;
    return SUCCESS;
}

// 6.6. Метод дихотомии

static int sign_of(double v) {
    return (v > 0.0) - (v < 0.0);
}

// корень f(x) = 0 на [a; b] делением пополам; на концах нужны разные знаки
static status_t bisection(double a, double b, double eps, func_t f, double *root) {
    if (f == NULL || root == NULL) return ERR_NULL;
    if (!isfinite(a) || !isfinite(b) || !isfinite(eps) || eps <= 0.0 || a >= b) return ERR_VALUE;

    double fa = f(a), fb = f(b);
    if (!isfinite(fa) || !isfinite(fb)) return ERR_VALUE;
    int sign_a = sign_of(fa), sign_b = sign_of(fb);
    if (sign_a == 0) { *root = a; return SUCCESS; }
    if (sign_b == 0) { *root = b; return SUCCESS; }
    if (sign_a == sign_b) return ERR_NO_ROOT;

    while (b - a > eps) {
        double mid = a + (b - a) / 2.0;
        if (mid <= a || mid >= b) break;            // отрезок уже нельзя разделить в double
        double fm = f(mid);
        if (!isfinite(fm)) return ERR_VALUE;
        int sign_m = sign_of(fm);
        if (sign_m == 0) { *root = mid; return SUCCESS; }
        if (sign_m == sign_a) a = mid;
        else b = mid;
    }
    *root = a + (b - a) / 2.0;
    return SUCCESS;
}

// уравнения для демонстрации
static double eq_square_minus_two(double x) { return x * x - 2.0; }
static double eq_cos_minus_x(double x)      { return cos(x) - x; }
static double eq_cubic(double x)            { return x * x * x - x - 2.0; }
static double eq_no_root(double x)          { return x * x + 1.0; }

// демонстрация

static void show_error(status_t st) {
    printf("ошибка: %s\n", status_text(st));
}

static void show_double(const char *title, status_t st, double value) {
    printf("  %s: ", title);
    if (st == SUCCESS) printf("%.10g\n", value);
    else show_error(st);
}

static void demo_convex(const char *title, status_t st, int convex) {
    printf("  %s: ", title);
    if (st != SUCCESS) show_error(st);
    else printf("%s\n", convex ? "выпуклый" : "не выпуклый");
}

static void demo_polygons(void) {
    const double eps = 1e-9;
    int convex = 0;
    status_t st;

    printf("6.1. Выпуклость многоугольника\n");

    st = polygon_is_convex(&convex, eps, 4, 0.0, 0.0, 4.0, 0.0, 4.0, 4.0, 0.0, 4.0);
    demo_convex("квадрат", st, convex);

    st = polygon_is_convex(&convex, eps, 5, 0.0, 0.0, 2.0, 0.0, 4.0, 0.0, 4.0, 4.0, 0.0, 4.0);
    demo_convex("квадрат с вершиной на стороне", st, convex);

    st = polygon_is_convex(&convex, eps, 6, 0.0, 0.0, 4.0, 0.0, 4.0, 2.0, 2.0, 2.0, 2.0, 4.0, 0.0, 4.0);
    demo_convex("Г-образный (вогнутая вершина)", st, convex);

    st = polygon_is_convex(&convex, eps, 4, 0.0, 0.0, 4.0, 4.0, 4.0, 0.0, 0.0, 4.0);
    demo_convex("«бабочка» (повороты в разные стороны)", st, convex);

    {   // пятиконечная звезда: вершины правильного пятиугольника через одну
        double sx[5], sy[5];
        for (int k = 0; k < 5; k++) {
            sx[k] = cos(2.0 * pi_value() * (2 * k) / 5.0);
            sy[k] = sin(2.0 * pi_value() * (2 * k) / 5.0);
        }
        st = polygon_is_convex(&convex, eps, 5, sx[0], sy[0], sx[1], sy[1], sx[2], sy[2],
                               sx[3], sy[3], sx[4], sy[4]);
        demo_convex("звезда (повороты в одну сторону, но два оборота)", st, convex);
    }

    st = polygon_is_convex(&convex, eps, 3, 0.0, 0.0, 1.0, 1.0, 2.0, 2.0);
    demo_convex("три вершины на одной прямой", st, convex);

    st = polygon_is_convex(&convex, eps, 3, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0);
    demo_convex("вершина повторена", st, convex);

    st = polygon_is_convex(&convex, eps, 2, 0.0, 0.0, 1.0, 1.0);
    demo_convex("две вершины", st, convex);

    st = polygon_is_convex(&convex, eps, 3, 0.0, 0.0, 1.0, 0.0, NAN, 1.0);
    demo_convex("координата NaN", st, convex);
}

static void demo_polynomials(void) {
    double value = 0.0;
    status_t st;

    printf("\n6.2. Значение многочлена (коэффициенты от старшей степени)\n");

    st = polynomial_value(&value, 3.0, 3, 2.0, -6.0, 2.0, -1.0);
    show_double("2x^3 - 6x^2 + 2x - 1 при x = 3", st, value);

    st = polynomial_value(&value, -2.0, 4, 1.0, 0.0, -3.0, 0.5, 7.0);
    show_double("x^4 - 3x^2 + 0.5x + 7 при x = -2", st, value);

    st = polynomial_value(&value, 10.0, 0, 42.0);
    show_double("многочлен нулевой степени 42", st, value);

    st = polynomial_value(&value, 1e200, 2, 1.0, 0.0, 0.0);
    show_double("x^2 при x = 1e200", st, value);

    st = polynomial_value(&value, 1.0, -1);
    show_double("степень -1", st, value);
}

static void print_kaprekar(const char *title, int base, status_t st,
                           const char **found, size_t found_count) {
    printf("  основание %2d, %s: ", base, title);
    if (st != SUCCESS) { show_error(st); return; }
    if (found_count == 0) { printf("нет\n"); return; }
    for (size_t i = 0; i < found_count; i++)
        printf("%s%s", found[i], i + 1 < found_count ? " " : "\n");
}

static void demo_kaprekar(void) {
    const char *found[16];
    size_t found_count = 0;
    status_t st;

    printf("\n6.3. Числа Капрекара среди переданных строк\n");

    st = find_kaprekar(10, 13, found, &found_count, "1", "9", "45", "55", "99", "297", "703",
                       "999", "1000", "7", "0", "10", "100");
    print_kaprekar("1 9 45 55 99 297 703 999 1000 7 0 10 100", 10, st, found, found_count);

    st = find_kaprekar(16, 12, found, &found_count, "1", "6", "2", "a", "7", "F", "10", "33",
                       "34", "55", "AB", "AC");
    print_kaprekar("1 6 2 a 7 F 10 33 34 55 AB AC", 16, st, found, found_count);

    st = find_kaprekar(10, 2, found, &found_count, "9", "12G");
    print_kaprekar("9 12G (недопустимая цифра)", 10, st, found, found_count);

    st = find_kaprekar(16, 1, found, &found_count, "FFFFFFFFF");
    print_kaprekar("FFFFFFFFF (слишком велико)", 16, st, found, found_count);

    st = find_kaprekar(1, 1, found, &found_count, "1");
    print_kaprekar("1 (недопустимое основание)", 1, st, found, found_count);
}

static void demo_geometric_mean(void) {
    const double eps = 1e-12;
    double mean = 0.0;
    status_t st;

    printf("\n6.4. Среднее геометрическое\n");

    st = geometric_mean(&mean, eps, 2, 2.0, 8.0);
    show_double("(2, 8)", st, mean);

    st = geometric_mean(&mean, eps, 3, 1.0, 10.0, 100.0);
    show_double("(1, 10, 100)", st, mean);

    st = geometric_mean(&mean, eps, 2, 0.0, 5.0);
    show_double("(0, 5)", st, mean);

    st = geometric_mean(&mean, eps, 3, 1e200, 1e200, 1e200);
    show_double("(1e200, 1e200, 1e200)", st, mean);

    st = geometric_mean(&mean, eps, 2, -1.0, 4.0);
    show_double("(-1, 4)", st, mean);

    st = geometric_mean(&mean, eps, 0);
    show_double("пустой набор", st, mean);
}

static void demo_power(void) {
    const double eps = 1e-12;
    const double bases[] = {2.0, 2.0, 1.5, -2.0, 0.0, 0.0, 0.0, 10.0, 2.0, 7.0};
    const long long exps[] = {10, -3, 7, 5, 5, 0, -1, 400, -1100, 0};
    double value = 0.0;

    printf("\n6.5. Быстрое возведение в степень (в скобках — стандартная pow)\n");
    for (size_t i = 0; i < sizeof bases / sizeof bases[0]; i++) {
        status_t st = power_fast(&value, bases[i], exps[i], eps);
        printf("  %.10g ^ %lld = ", bases[i], exps[i]);
        if (st == SUCCESS) printf("%.10g  (%.10g)\n", value, pow(bases[i], (double)exps[i]));
        else show_error(st);
    }
}

static void demo_bisection(void) {
    typedef struct {
        const char *title;
        func_t f;
        double a, b, eps;
    } Case;

    const Case cases[] = {
        {"x^2 - 2",     eq_square_minus_two, 0.0, 2.0, 1e-3},
        {"x^2 - 2",     eq_square_minus_two, 0.0, 2.0, 1e-12},
        {"cos(x) - x",  eq_cos_minus_x,      0.0, 1.0, 1e-6},
        {"x^3 - x - 2", eq_cubic,            1.0, 2.0, 1e-8},
        {"x^2 + 1",     eq_no_root,         -1.0, 1.0, 1e-6},
        {"x^2 - 2",     eq_square_minus_two, 2.0, 0.0, 1e-6},
    };

    printf("\n6.6. Метод дихотомии\n");
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        double root = 0.0;
        status_t st = bisection(cases[i].a, cases[i].b, cases[i].eps, cases[i].f, &root);
        printf("  %s на [%g; %g], eps = %g: ", cases[i].title, cases[i].a, cases[i].b, cases[i].eps);
        if (st == SUCCESS) printf("корень %.12f, f(корень) = %.2e\n", root, cases[i].f(root));
        else show_error(st);
    }
}

int main(void) {
    demo_polygons();
    demo_polynomials();
    demo_kaprekar();
    demo_geometric_mean();
    demo_power();
    demo_bisection();
    return SUCCESS;
}