#include <cstdio>
#include <cstdlib>

extern int run_utf8_label_tests();
extern int run_wb_master_activity_tests();
extern int run_registers_tests();
extern int run_modbus_rules_tests();
extern int run_dirty_mask_tests();
extern int run_mb_areas_tests();
extern int run_bank_new_tests();
extern int run_mech_regs_tests();
extern int run_register_access_tests();
extern int run_esp_mb_callbacks_tests();
extern int run_command_ack_tests();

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
    RUN(run_utf8_label_tests);
    RUN(run_wb_master_activity_tests);
    RUN(run_registers_tests);
    RUN(run_modbus_rules_tests);
    RUN(run_dirty_mask_tests);
    RUN(run_mb_areas_tests);
    RUN(run_bank_new_tests);
    RUN(run_mech_regs_tests);
    RUN(run_register_access_tests);
    RUN(run_esp_mb_callbacks_tests);
    RUN(run_command_ack_tests);
    if (failures != 0) {
        std::fprintf(stderr, "%d test suite(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("All tests passed\n");
    return EXIT_SUCCESS;
}