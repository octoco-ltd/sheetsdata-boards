idf_component_register(SRCS "main.c" "logic.c" "lights.c" "scd41.c" "radio.c" "port.c"
    PRIV_REQUIRES esp_adc esp_driver_gpio esp_driver_i2c esp_driver_rmt esp_driver_usb_serial_jtag esp_http_server esp_wifi esp_netif esp_event nvs_flash esp_timer esp_hw_support
    EMBED_TXTFILES "page.html" "setup.html")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
