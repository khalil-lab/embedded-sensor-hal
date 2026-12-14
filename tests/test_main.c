#include <stdio.h>

int run_bme280_tests(void);

int main(void)
{
    int failures = run_bme280_tests();
    if (failures == 0) {
        printf("ALL TESTS PASSED\n");
        return 0;
    }
    printf("%d TEST(S) FAILED\n", failures);
    return 1;
}
