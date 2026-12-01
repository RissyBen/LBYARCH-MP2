/* ============================================================================
 * File: main.c
 * Course: LBYARCH - x86-64 SIMD Programming Assignment (MP2)
 * Description:
 *   C driver program for multi-car 1KM acceleration computation.
 *   Responsibilities:
 *     1. Collect inputs (interactive / stdin / random benchmark generator)
 *     2. Dynamically allocate memory for Y x 3 float input matrix and outputs
 *     3. Pass parameters to both C reference and x86-64 scalar SIMD kernels
 *     4. Verify output correctness (x86-64 vs C reference)
 *     5. Time ONLY the kernel functions for Y = {10, 100, 1000, 10000}
 *        over 30 runs to compute average execution time.
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>

#define NUM_RUNS 30
#define RANDOM_SEED 20261201U

/* External x86-64 assembly kernel implemented in accel.asm */
extern void compute_acceleration_asm(int rows, const float *matrix, int *output);

/* ----------------------------------------------------------------------------
 * C Reference Kernel
 * Mirrors the exact single-precision arithmetic and IEEE-754 round-to-nearest-
 * even conversion (cvtss2si / lrintf) performed in accel.asm.
 * ---------------------------------------------------------------------------- */
void compute_acceleration_c(int rows, const float *matrix, int *output) {
    for (int i = 0; i < rows; i++) {
        float vi = matrix[i * 3 + 0];
        float vf = matrix[i * 3 + 1];
        float t  = matrix[i * 3 + 2];

        float dv_kmh = vf - vi;
        float dv_ms  = (dv_kmh * 1000.0f) / 3600.0f;
        float accel  = dv_ms / t;

        output[i] = (int)lrintf(accel);
    }
}

/* Helper to compute exact float acceleration for display/inspection */
static float compute_exact_float_accel(float vi, float vf, float t) {
    return (((vf - vi) * 1000.0f) / 3600.0f) / t;
}

/* High-resolution timer helper using Windows QueryPerformanceCounter (in us) */
static double get_elapsed_microseconds(LARGE_INTEGER start, LARGE_INTEGER end, LARGE_INTEGER freq) {
    return ((double)(end.QuadPart - start.QuadPart) * 1000000.0) / (double)freq.QuadPart;
}

/* Random float in [min_val, max_val] */
static float rand_float_range(float min_val, float max_val) {
    float scale = (float)rand() / (float)RAND_MAX;
    return min_val + scale * (max_val - min_val);
}

/* Populate Y x 3 matrix with realistic 1KM car acceleration test values */
static void generate_random_car_matrix(int rows, float *matrix) {
    for (int i = 0; i < rows; i++) {
        /* ~25% cold start (0.0 km/h), ~75% hot start (20.0 to 100.0 km/h) */
        float vi = (i % 4 == 0) ? 0.0f : rand_float_range(20.0f, 100.0f);
        /* Final velocity at 1KM mark: Vi + 30.0 to 210.0 km/h */
        float vf = vi + rand_float_range(30.0f, 210.0f);
        /* Time to cover 1KM: 5.0 to 30.0 seconds (strictly > 0) */
        float t  = rand_float_range(5.0f, 30.0f);

        matrix[i * 3 + 0] = vi;
        matrix[i * 3 + 1] = vf;
        matrix[i * 3 + 2] = t;
    }
}

/* Parse a row containing 3 floats separated by commas and/or whitespace */
static int parse_three_floats(const char *line, float *vi, float *vf, float *t) {
    char buf[256];
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    /* Replace commas with spaces so sscanf handles both "a, b, c" and "a b c" */
    for (size_t i = 0; buf[i] != '\0'; i++) {
        if (buf[i] == ',') {
            buf[i] = ' ';
        }
    }
    return sscanf(buf, "%f %f %f", vi, vf, t) == 3;
}

/* Verify that all x86-64 outputs match C reference outputs */
static int check_correctness(int rows, const int *out_c, const int *out_asm, int *first_bad_idx) {
    int mismatches = 0;
    *first_bad_idx = -1;
    for (int i = 0; i < rows; i++) {
        if (out_c[i] != out_asm[i]) {
            if (*first_bad_idx == -1) {
                *first_bad_idx = i;
            }
            mismatches++;
        }
    }
    return mismatches;
}

/* ----------------------------------------------------------------------------
 * Mode 1: Specification Sample Matrix Test (Y = 3)
 * ---------------------------------------------------------------------------- */
static int run_sample_test(void) {
    const int rows = 3;
    const float sample_values[9] = {
         0.0f,  62.5f, 10.1f,
        60.0f, 122.3f,  5.5f,
        30.0f, 160.7f,  7.8f
    };
    const int expected_spec[3] = { 2, 3, 5 };

    float *matrix  = (float *)malloc((size_t)rows * 3 * sizeof(float));
    int   *out_c   = (int *)malloc((size_t)rows * sizeof(int));
    int   *out_asm = (int *)malloc((size_t)rows * sizeof(int));

    if (!matrix || !out_c || !out_asm) {
        fprintf(stderr, "Error: Memory allocation failed in sample test.\n");
        free(matrix);
        free(out_c);
        free(out_asm);
        return 1;
    }

    memcpy(matrix, sample_values, sizeof(sample_values));

    compute_acceleration_c(rows, matrix, out_c);
    compute_acceleration_asm(rows, matrix, out_asm);

    printf("================================================================================\n");
    printf("  1. SPECIFICATION SAMPLE MATRIX VERIFICATION (Y = 3)\n");
    printf("================================================================================\n");
    printf("Input:\n%d\n", rows);
    for (int i = 0; i < rows; i++) {
        printf("%.1f, %.1f, %.1f\n",
               matrix[i * 3 + 0], matrix[i * 3 + 1], matrix[i * 3 + 2]);
    }

    printf("\nOutput (x86-64 Integer Acceleration in m/s^2):\n");
    for (int i = 0; i < rows; i++) {
        printf("%d\n", out_asm[i]);
    }

    printf("\nDetailed Row-by-Row Correctness Check:\n");
    printf("--------------------------------------------------------------------------------\n");
    printf("Row |   Vi (km/h) |   Vf (km/h) |   T (s) | Float (m/s^2) | C Out | ASM Out | Spec\n");
    printf("--------------------------------------------------------------------------------\n");

    int all_ok = 1;
    for (int i = 0; i < rows; i++) {
        float vi = matrix[i * 3 + 0];
        float vf = matrix[i * 3 + 1];
        float t  = matrix[i * 3 + 2];
        float exact = compute_exact_float_accel(vi, vf, t);
        int row_ok = (out_c[i] == out_asm[i]) && (out_asm[i] == expected_spec[i]);
        if (!row_ok) all_ok = 0;

        printf(" %2d | %11.2f | %11.2f | %7.2f | %13.4f | %5d | %7d | %4d [%s]\n",
               i, vi, vf, t, exact, out_c[i], out_asm[i], expected_spec[i],
               row_ok ? "OK" : "FAIL");
    }
    printf("--------------------------------------------------------------------------------\n");
    printf("Sample Test Status: %s (3/3 matched C reference & specification)\n\n",
           all_ok ? "PASS" : "FAIL");

    free(matrix);
    free(out_c);
    free(out_asm);
    return all_ok ? 0 : 1;
}

/* ----------------------------------------------------------------------------
 * Mode 2: Performance Benchmark & Correctness Check
 * Sizes: Y = {10, 100, 1000, 10000}, >= 30 runs each.
 * Times ONLY the C function and ONLY the x86-64 ASM function.
 * ---------------------------------------------------------------------------- */
static int run_benchmarks(void) {
    const int sizes[] = { 10, 100, 1000, 10000 };
    const int num_sizes = (int)(sizeof(sizes) / sizeof(sizes[0]));

    double avg_c_us[4]   = { 0.0 };
    double avg_asm_us[4] = { 0.0 };
    int    mismatches[4] = { 0 };

    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    srand(RANDOM_SEED);

    printf("================================================================================\n");
    printf("  2. PERFORMANCE BENCHMARK & CORRECTNESS CHECK (%d RUNS PER INPUT SIZE)\n", NUM_RUNS);
    printf("================================================================================\n");

    int total_failures = 0;

    for (int s = 0; s < num_sizes; s++) {
        int rows = sizes[s];

        float *matrix  = (float *)malloc((size_t)rows * 3 * sizeof(float));
        int   *out_c   = (int *)malloc((size_t)rows * sizeof(int));
        int   *out_asm = (int *)malloc((size_t)rows * sizeof(int));

        if (!matrix || !out_c || !out_asm) {
            fprintf(stderr, "Error: Memory allocation failed for Y = %d.\n", rows);
            free(matrix);
            free(out_c);
            free(out_asm);
            return 1;
        }

        generate_random_car_matrix(rows, matrix);

        /* Untimed warm-up & correctness verification pass */
        compute_acceleration_c(rows, matrix, out_c);
        compute_acceleration_asm(rows, matrix, out_asm);

        int bad_idx = -1;
        mismatches[s] = check_correctness(rows, out_c, out_asm, &bad_idx);
        if (mismatches[s] > 0) {
            total_failures += mismatches[s];
        }

        /* Time ONLY the C kernel across NUM_RUNS iterations */
        double total_c_us = 0.0;
        for (int r = 0; r < NUM_RUNS; r++) {
            LARGE_INTEGER t0, t1;
            QueryPerformanceCounter(&t0);
            compute_acceleration_c(rows, matrix, out_c);
            QueryPerformanceCounter(&t1);
            total_c_us += get_elapsed_microseconds(t0, t1, freq);
        }
        avg_c_us[s] = total_c_us / (double)NUM_RUNS;

        /* Time ONLY the x86-64 ASM kernel across NUM_RUNS iterations */
        double total_asm_us = 0.0;
        for (int r = 0; r < NUM_RUNS; r++) {
            LARGE_INTEGER t0, t1;
            QueryPerformanceCounter(&t0);
            compute_acceleration_asm(rows, matrix, out_asm);
            QueryPerformanceCounter(&t1);
            total_asm_us += get_elapsed_microseconds(t0, t1, freq);
        }
        avg_asm_us[s] = total_asm_us / (double)NUM_RUNS;

        /* Print preview of first 3 cars + correctness result for this size */
        printf("\n[Size Y = %-5d] Sample Preview (first 3 cars) & Correctness:\n", rows);
        for (int i = 0; i < 3 && i < rows; i++) {
            float vi = matrix[i * 3 + 0];
            float vf = matrix[i * 3 + 1];
            float t  = matrix[i * 3 + 2];
            float exact = compute_exact_float_accel(vi, vf, t);
            printf("  Car %-2d: Vi=%6.2f km/h, Vf=%6.2f km/h, T=%5.2f s -> %.4f m/s^2 | C=%d, ASM=%d\n",
                   i, vi, vf, t, exact, out_c[i], out_asm[i]);
        }
        if (mismatches[s] == 0) {
            printf("  Correctness Check: [PASS] %d/%d elements matched (0 mismatches)\n", rows, rows);
        } else {
            printf("  Correctness Check: [FAIL] %d mismatches (first at row %d: C=%d, ASM=%d)\n",
                   mismatches[s], bad_idx, out_c[bad_idx], out_asm[bad_idx]);
        }

        free(matrix);
        free(out_c);
        free(out_asm);
    }

    printf("\n================================================================================\n");
    printf("  AVERAGE EXECUTION TIME SUMMARY (%d RUNS EACH, KERNEL FUNCTION ONLY)\n", NUM_RUNS);
    printf("================================================================================\n");
    printf("  Rows (Y) |   C Avg Time (us) | ASM Avg Time (us) | ASM Avg Time (ms) | Speedup | Check\n");
    printf("--------------------------------------------------------------------------------\n");
    for (int s = 0; s < num_sizes; s++) {
        double speedup = (avg_asm_us[s] > 0.0) ? (avg_c_us[s] / avg_asm_us[s]) : 0.0;
        printf("  %8d | %17.4f | %17.4f | %17.6f | %6.2fx | %s\n",
               sizes[s],
               avg_c_us[s],
               avg_asm_us[s],
               avg_asm_us[s] / 1000.0,
               speedup,
               (mismatches[s] == 0) ? "PASS" : "FAIL");
    }
    printf("================================================================================\n");

    return (total_failures == 0) ? 0 : 1;
}

/* ----------------------------------------------------------------------------
 * Mode 3: Manual / Stdin Matrix Input
 * Supports exact specification format:
 *   3
 *   0.0, 62.5, 10.1
 *   60.0, 122.3, 5.5
 *   30.0, 160.7, 7.8
 * ---------------------------------------------------------------------------- */
static int run_manual_input(int quiet_prompts) {
    char line[256];
    int rows = 0;

    if (!quiet_prompts) {
        printf("\nEnter number of cars (Y): ");
        fflush(stdout);
    }

    while (fgets(line, sizeof(line), stdin)) {
        if (sscanf(line, "%d", &rows) == 1) {
            break;
        }
    }

    if (rows <= 0) {
        fprintf(stderr, "Error: Number of cars (Y) must be a positive integer.\n");
        return 1;
    }

    float *matrix  = (float *)malloc((size_t)rows * 3 * sizeof(float));
    int   *out_c   = (int *)malloc((size_t)rows * sizeof(int));
    int   *out_asm = (int *)malloc((size_t)rows * sizeof(int));

    if (!matrix || !out_c || !out_asm) {
        fprintf(stderr, "Error: Memory allocation failed for Y = %d.\n", rows);
        free(matrix);
        free(out_c);
        free(out_asm);
        return 1;
    }

    if (!quiet_prompts) {
        printf("Enter %d rows of: Vi (km/h), Vf (km/h), T (s)  [e.g., 0.0, 62.5, 10.1]\n", rows);
    }

    for (int i = 0; i < rows; i++) {
        if (!quiet_prompts) {
            printf("Row %d: ", i + 1);
            fflush(stdout);
        }
        if (!fgets(line, sizeof(line), stdin)) {
            fprintf(stderr, "Error: Unexpected end of input on row %d.\n", i + 1);
            free(matrix);
            free(out_c);
            free(out_asm);
            return 1;
        }
        float vi = 0.0f, vf = 0.0f, t = 0.0f;
        if (!parse_three_floats(line, &vi, &vf, &t) || t == 0.0f) {
            fprintf(stderr, "Error: Invalid row format or zero time on row %d (expected: Vi, Vf, T).\n", i + 1);
            free(matrix);
            free(out_c);
            free(out_asm);
            return 1;
        }
        matrix[i * 3 + 0] = vi;
        matrix[i * 3 + 1] = vf;
        matrix[i * 3 + 2] = t;
    }

    compute_acceleration_c(rows, matrix, out_c);
    compute_acceleration_asm(rows, matrix, out_asm);

    int bad_idx = -1;
    int mismatches = check_correctness(rows, out_c, out_asm, &bad_idx);

    if (!quiet_prompts) {
        printf("\nOutput (Integer acceleration values in m/s^2):\n");
    }
    for (int i = 0; i < rows; i++) {
        printf("%d\n", out_asm[i]);
    }

    if (!quiet_prompts) {
        printf("\nCorrectness Check vs C Reference: %s (%d/%d matched)\n",
               (mismatches == 0) ? "PASS" : "FAIL", rows - mismatches, rows);
    }

    free(matrix);
    free(out_c);
    free(out_asm);
    return (mismatches == 0) ? 0 : 1;
}

int main(int argc, char *argv[]) {
    if (argc > 1) {
        if (strcmp(argv[1], "--suite") == 0) {
            int rc1 = run_sample_test();
            int rc2 = run_benchmarks();
            return (rc1 == 0 && rc2 == 0) ? 0 : 1;
        } else if (strcmp(argv[1], "--sample") == 0) {
            return run_sample_test();
        } else if (strcmp(argv[1], "--benchmark") == 0) {
            return run_benchmarks();
        } else if (strcmp(argv[1], "--stdin") == 0) {
            return run_manual_input(1);
        } else {
            printf("Usage: %s [--suite | --sample | --benchmark | --stdin]\n", argv[0]);
            return 1;
        }
    }

    /* Interactive menu when invoked with no command-line arguments */
    for (;;) {
        char choice_buf[64];
        int choice = -1;

        printf("\n================================================================================\n");
        printf("  LBYARCH MP2: Car Acceleration Calculator (C & x86-64 Scalar SIMD)\n");
        printf("================================================================================\n");
        printf("  [1] Enter custom car matrix (manual input)\n");
        printf("  [2] Run specification sample test (Y = 3) + correctness check\n");
        printf("  [3] Run performance benchmark & correctness check (Y = 10..10000, 30 runs)\n");
        printf("  [4] Run full verification & benchmark suite ([2] + [3])\n");
        printf("  [0] Exit\n");
        printf("Select option: ");
        fflush(stdout);

        if (!fgets(choice_buf, sizeof(choice_buf), stdin)) {
            break;
        }
        if (sscanf(choice_buf, "%d", &choice) != 1) {
            continue;
        }

        if (choice == 0) {
            break;
        } else if (choice == 1) {
            run_manual_input(0);
        } else if (choice == 2) {
            run_sample_test();
        } else if (choice == 3) {
            run_benchmarks();
        } else if (choice == 4) {
            run_sample_test();
            run_benchmarks();
        } else {
            printf("Invalid option. Please choose 0-4.\n");
        }
    }

    return 0;
}
