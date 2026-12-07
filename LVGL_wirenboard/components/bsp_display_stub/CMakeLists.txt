idf_component_register(
    SRCS "bsp_panel_stub.c"
    INCLUDE_DIRS "include"
    REQUIRES driver esp_lcd esp_lvgl_port lvgl
)