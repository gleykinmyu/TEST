#include <cstdio>
#include <cstdlib>

extern int run_button_model_tests();
extern int run_utf8_label_tests();
extern int run_modbus_rtu_tests();
extern int run_modbus_server_tests();
extern int run_modbus_discrete_tests();
extern int run_fast_modbus_tests();
extern int run_wb_master_activity_tests();
extern int run_modbus_label_partial_tests();

#define RUN(suite)                                                                                 \
    do {                                                                                           \
        const int rc = suite();                                                                    \
        if (rc != 0) {                                                                             \
            std::fprintf(stderr, "FAIL: %s (%d)\n", #suite, rc);                                   \
            failures++;                                                                            \
        }                                                                                          \
    } while (0)

int main() {
    int failures = 0;
    RUN(run_button_model_tests);
    RUN(run_utf8_label_tests);
    RUN(run_modbus_rtu_tests);
    RUN(run_modbus_server_tests);
    RUN(run_modbus_discrete_tests);
    RUN(run_fast_modbus_tests);
    RUN(run_wb_master_activity_tests);
    RUN(run_modbus_label_partial_tests);
    if (failures != 0) {
        std::fprintf(stderr, "%d test suite(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("All tests passed\n");
    return EXIT_SUCCESS;
}